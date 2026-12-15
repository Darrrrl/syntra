#include "engine/Renderer.h"

#include "model/Model.h"

namespace syntra
{
Renderer::Renderer() { retiredOverflow.reserve (16); }

Renderer::~Renderer()
{
    // Only valid once the audio callback has been removed.
    delete pending.exchange (nullptr);
    delete current;
    collectGarbage();
}

void Renderer::publish (std::unique_ptr<RenderSnapshot> snapshot)
{
    auto* old = pending.exchange (snapshot.release(), std::memory_order_acq_rel);
    delete old; // never seen by the audio thread
}

void Renderer::collectGarbage()
{
    RenderSnapshot* s = nullptr;
    while (retired.pop (s))
        delete s;
}

bool Renderer::pushCommand (const EngineCommand& c) noexcept { return commands.push (c); }

void Renderer::setDeviceConfig (double sampleRate, int maxBlockSize) noexcept
{
    deviceSampleRate.store (sampleRate);
    deviceMaxBlock.store (maxBlockSize);
}

TransportState Renderer::getTransportState() const noexcept
{
    TransportState s;
    s.playing = playing.load();
    s.tick = tick.load();
    s.bpm = bpm.load();
    s.mode = mode.load() == 0 ? PlayMode::Pattern : PlayMode::Song;
    s.loopStart = loopStart.load();
    s.loopEnd = loopEnd.load();
    return s;
}

MeterReading Renderer::readMeter (int insert) const noexcept
{
    if (!juce::isPositiveAndBelow (insert, kMaxInserts))
        return {};
    auto& m = meters[(size_t)insert];
    MeterReading r;
    r.peakL = m.peakL.exchange (0.0f);
    r.peakR = m.peakR.exchange (0.0f);
    r.rmsL = m.rmsL.load();
    r.rmsR = m.rmsR.load();
    return r;
}

void Renderer::sendAllNotesOff() noexcept
{
    if (current == nullptr)
        return;
    for (auto& ch : current->channels)
    {
        const juce::uint8 allNotesOff[] = {0xb0, 123, 0};
        const juce::uint8 allSoundOff[] = {0xb0, 120, 0};
        ch.midi.addEvent (allNotesOff, 3, 0);
        ch.midi.addEvent (allSoundOff, 3, 0);
    }
}

void Renderer::handleCommand (const EngineCommand& c) noexcept
{
    switch (c.type)
    {
    case EngineCommand::Type::NoteOn:
    case EngineCommand::Type::NoteOff:
    {
        if (current == nullptr)
            return;
        for (auto& ch : current->channels)
        {
            if (ch.idHash != c.channelHash)
                continue;
            const auto status = (juce::uint8)(c.type == EngineCommand::Type::NoteOn ? 0x90 : 0x80);
            const auto vel =
                (juce::uint8)juce::jlimit (c.type == EngineCommand::Type::NoteOn ? 1 : 0, 127, juce::roundToInt (c.velocity * 127.0f));
            const juce::uint8 data[] = {status, (juce::uint8)juce::jlimit (0, 127, c.key), vel};
            ch.midi.addEvent (data, 3, 0);
        }
        break;
    }
    case EngineCommand::Type::AllNotesOff:
        sendAllNotesOff();
        break;
    case EngineCommand::Type::Play:
        playing.store (true);
        break;
    case EngineCommand::Type::Stop:
        playing.store (false);
        sendAllNotesOff();
        break;
    case EngineCommand::Type::SetPosition:
        tick.store (juce::jmax ((juce::int64)0, c.a));
        tickFraction = 0.0;
        break;
    case EngineCommand::Type::SetLoop:
        loopStart.store (c.a);
        loopEnd.store (c.b);
        break;
    case EngineCommand::Type::SetMode:
        mode.store ((int)c.a);
        break;
    }
}

void Renderer::updateMeter (int insert, const float* l, const float* r, int numSamples) noexcept
{
    float peakL = 0.0f, peakR = 0.0f;
    double sumL = 0.0, sumR = 0.0;
    for (int i = 0; i < numSamples; ++i)
    {
        const float a = std::abs (l[i]), b = std::abs (r[i]);
        peakL = juce::jmax (peakL, a);
        peakR = juce::jmax (peakR, b);
        sumL += (double)a * a;
        sumR += (double)b * b;
    }

    auto& m = meters[(size_t)insert];
    if (peakL > m.peakL.load (std::memory_order_relaxed))
        m.peakL.store (peakL, std::memory_order_relaxed);
    if (peakR > m.peakR.load (std::memory_order_relaxed))
        m.peakR.store (peakR, std::memory_order_relaxed);
    if (numSamples > 0)
    {
        m.rmsL.store ((float)std::sqrt (sumL / numSamples), std::memory_order_relaxed);
        m.rmsR.store ((float)std::sqrt (sumR / numSamples), std::memory_order_relaxed);
    }
}

void Renderer::process (float* const* output, int numOutputChannels, int numSamples) noexcept
{
    if (auto* next = pending.exchange (nullptr, std::memory_order_acq_rel))
    {
        if (current == nullptr || retired.push (current))
        {
            current = next;
        }
        else
        {
            // Garbage queue full (message thread not collecting). Keep the current snapshot and
            // retry the new one next block.
            RenderSnapshot* expected = nullptr;
            if (!pending.compare_exchange_strong (expected, next))
                juce::ignoreUnused (expected); // a newer snapshot is pending; `next` leaks (should never happen)
        }
        if (current != nullptr)
            bpm.store (current->bpm);
    }

    EngineCommand c;
    while (commands.pop (c))
        handleCommand (c);

    for (int ch = 0; ch < numOutputChannels; ++ch)
        if (output[ch] != nullptr)
            juce::FloatVectorOperations::clear (output[ch], numSamples);

    const bool ready = current != nullptr && current->sampleRate == deviceSampleRate.load() && numOutputChannels > 0;
    outputActive.store (ready);
    if (!ready)
        return;

    const int chunk = juce::jmax (1, current->maxBlockSize);
    for (int offset = 0; offset < numSamples; offset += chunk)
        processChunk (output, numOutputChannels, offset, juce::jmin (chunk, numSamples - offset));

    if (playing.load())
    {
        const double ticksPerSample = current->bpm / 60.0 * kPpq / current->sampleRate;
        tickFraction += ticksPerSample * numSamples;
        const auto whole = (juce::int64)tickFraction;
        tickFraction -= (double)whole;
        auto t = tick.load() + whole;
        const auto ls = loopStart.load(), le = loopEnd.load();
        if (le > ls && t >= le)
            t = ls + (t - ls) % (le - ls);
        tick.store (t);
    }
}

void Renderer::processChunk (float* const* output, int numOutputChannels, int offset, int numSamples) noexcept
{
    float* outL = output[0] + offset;
    float* outR = (numOutputChannels > 1 && output[1] != nullptr ? output[1] : output[0]) + offset;

    for (auto& ch : current->channels)
    {
        auto* proc = ch.processor.get();
        const int procChannels =
            juce::jmin (ch.scratch.getNumChannels(), juce::jmax (proc->getTotalNumInputChannels(), proc->getTotalNumOutputChannels()));
        if (procChannels <= 0)
        {
            ch.midi.clear();
            continue;
        }

        juce::AudioBuffer<float> view (ch.scratch.getArrayOfWritePointers(), procChannels, numSamples);
        view.clear();
        proc->processBlock (view, ch.midi);
        ch.midi.clear();

        if (ch.muted)
            continue;

        const float* srcL = view.getReadPointer (0);
        const float* srcR = view.getReadPointer (procChannels > 1 ? 1 : 0);
        juce::FloatVectorOperations::addWithMultiply (outL, srcL, ch.gainL, numSamples);
        if (outR != outL)
            juce::FloatVectorOperations::addWithMultiply (outR, srcR, ch.gainR, numSamples);
    }

    juce::FloatVectorOperations::multiply (outL, current->masterGain, numSamples);
    if (outR != outL)
        juce::FloatVectorOperations::multiply (outR, current->masterGain, numSamples);

    updateMeter (0, outL, outR, numSamples);
}
} // namespace syntra
