#include "engine/Engine.h"

#include "model/Model.h"

namespace syntra
{
Engine::Engine (juce::ValueTree p, juce::UndoManager& um, EngineOptions opts) : project (std::move (p)), undoManager (um), options (opts)
{
    project.addListener (this);

    if (options.openAudioDevice)
    {
        deviceError = deviceManager.initialiseWithDefaultDevices (0, 2);
        if (deviceError.isNotEmpty())
            DBG ("Audio device error: " << deviceError);
        deviceManager.addAudioCallback (this);
    }
    else
    {
        renderer.setDeviceConfig (options.offlineSampleRate, options.offlineBlockSize);
    }

    rebuildNow();
    startTimerHz (10);
}

Engine::~Engine()
{
    stopTimer();
    cancelPendingUpdate();
    project.removeListener (this);
    if (options.openAudioDevice)
    {
        deviceManager.removeAudioCallback (this);
        deviceManager.closeAudioDevice();
    }
}

// ---- transport ---------------------------------------------------------------------------------
void Engine::play() { renderer.pushCommand ({EngineCommand::Type::Play}); }
void Engine::stop() { renderer.pushCommand ({EngineCommand::Type::Stop}); }
void Engine::togglePlay() { getTransportState().playing ? stop() : play(); }

void Engine::setPlayMode (PlayMode m)
{
    EngineCommand c{EngineCommand::Type::SetMode};
    c.a = m == PlayMode::Pattern ? 0 : 1;
    renderer.pushCommand (c);
}

void Engine::setPositionTicks (int64_t t)
{
    EngineCommand c{EngineCommand::Type::SetPosition};
    c.a = t;
    renderer.pushCommand (c);
}

void Engine::setLoop (int64_t start, int64_t end)
{
    EngineCommand c{EngineCommand::Type::SetLoop};
    c.a = start;
    c.b = end;
    renderer.pushCommand (c);
}

void Engine::setRecordArmed (bool b) { recordArmed = b; }
void Engine::setMetronome (bool b) { metronome = b; }

TransportState Engine::getTransportState() const
{
    auto s = renderer.getTransportState();
    s.recording = s.playing && recordArmed;
    return s;
}

void Engine::previewNote (const juce::String& channelId, int key, float velocity, bool on)
{
    EngineCommand c{on ? EngineCommand::Type::NoteOn : EngineCommand::Type::NoteOff};
    c.channelHash = channelId.hashCode64();
    c.key = key;
    c.velocity = velocity;
    renderer.pushCommand (c);
}

void Engine::previewFile (const juce::File&) {} // M1
void Engine::stopPreview() {}                   // M1

MeterReading Engine::getInsertMeter (int insert) const { return renderer.readMeter (insert); }

float Engine::getCpuLoad() const
{
    return options.openAudioDevice ? (float)const_cast<juce::AudioDeviceManager&> (deviceManager).getCpuUsage() : 0.0f;
}

juce::AudioProcessor* Engine::getChannelProcessor (const juce::String& channelId)
{
    auto it = channelPool.find (channelId);
    if (it == channelPool.end())
    {
        syncPool();
        it = channelPool.find (channelId);
    }
    return it != channelPool.end() ? it->second.processor.get() : nullptr;
}

juce::AudioProcessor* Engine::getSlotProcessor (int, int) { return nullptr; } // M3

void Engine::startMidiLearn (const juce::String& target) { juce::ignoreUnused (target); } // M4

// ---- snapshot building -------------------------------------------------------------------------
void Engine::syncPool()
{
    const double rate = renderer.getSampleRate();
    Project view (project);
    juce::StringArray seen;

    for (auto& ch : view.getChannels())
    {
        const auto id = ch.getId();
        seen.add (id);
        auto& entry = channelPool[id];

        if (entry.processor == nullptr || entry.processorType != ch.getProcessorType())
        {
            entry = {};
            entry.processorType = ch.getProcessorType();
            if (auto created = createProcessorForType (entry.processorType))
            {
                restoreProcessorState (*created, ch.getProcessorState());
                entry.processor = std::shared_ptr<juce::AudioProcessor> (created.release());
            }
        }

        if (entry.processor != nullptr && entry.preparedRate != rate)
        {
            entry.processor->setRateAndBufferSizeDetails (rate, kInternalBlockSize);
            entry.processor->prepareToPlay (rate, kInternalBlockSize);
            entry.preparedRate = rate;
        }
    }

    for (auto it = channelPool.begin(); it != channelPool.end();)
        it = seen.contains (it->first) ? std::next (it) : channelPool.erase (it);
}

std::unique_ptr<RenderSnapshot> Engine::buildSnapshot()
{
    syncPool();

    Project view (project);
    auto snap = std::make_unique<RenderSnapshot>();
    snap->sampleRate = renderer.getSampleRate();
    snap->maxBlockSize = kInternalBlockSize;
    snap->bpm = view.getBpm();
    snap->masterGain = faderToGain (view.getMasterVolume());
    if (auto master = view.getInsert (0); master.isValid())
        snap->masterGain *= faderToGain (master.getVolume());

    const auto channels = view.getChannels();
    const bool anySolo = std::any_of (channels.begin(), channels.end(), [] (const Channel& c) { return c.isSolo(); });

    snap->channels.reserve (channels.size());
    for (auto& ch : channels)
    {
        auto it = channelPool.find (ch.getId());
        if (it == channelPool.end() || it->second.processor == nullptr)
            continue;

        RenderSnapshot::ChannelRender r;
        r.idHash = ch.getId().hashCode64();
        r.processor = it->second.processor;
        const float gain = faderToGain (ch.getVolume());
        const float pan = ch.getPan();
        r.gainL = gain * juce::jmin (1.0f, 1.0f - pan);
        r.gainR = gain * juce::jmin (1.0f, 1.0f + pan);
        r.muted = ch.isMuted() || (anySolo && !ch.isSolo());
        r.insert = ch.getMixerInsert();
        r.scratch.setSize (2, kInternalBlockSize);
        r.midi.ensureSize (4096);
        snap->channels.push_back (std::move (r));
    }
    return snap;
}

void Engine::rebuildNow()
{
    cancelPendingUpdate();
    renderer.publish (buildSnapshot());
}

void Engine::renderOffline (juce::AudioBuffer<float>& buffer)
{
    jassert (!options.openAudioDevice);
    renderer.process (buffer.getArrayOfWritePointers(), buffer.getNumChannels(), buffer.getNumSamples());
}

// ---- audio device ------------------------------------------------------------------------------
void Engine::audioDeviceAboutToStart (juce::AudioIODevice* device)
{
    renderer.setDeviceConfig (device->getCurrentSampleRate(), device->getCurrentBufferSizeSamples());
    triggerAsyncUpdate(); // processors get re-prepared on the message thread; output is silent until then
}

void Engine::audioDeviceIOCallbackWithContext (const float* const*, int, float* const* outputChannelData, int numOutputChannels,
                                               int numSamples, const juce::AudioIODeviceCallbackContext&)
{
    renderer.process (outputChannelData, numOutputChannels, numSamples);
}

// ---- model listener ----------------------------------------------------------------------------
void Engine::modelChanged (const juce::ValueTree& changed)
{
    for (auto t = changed; t.isValid(); t = t.getParent())
        if (t.hasType (ids::UI_STATE))
            return; // UI-only data never affects audio
    triggerAsyncUpdate();
}

void Engine::valueTreePropertyChanged (juce::ValueTree& t, const juce::Identifier&) { modelChanged (t); }
void Engine::valueTreeChildAdded (juce::ValueTree& parent, juce::ValueTree&) { modelChanged (parent); }
void Engine::valueTreeChildRemoved (juce::ValueTree& parent, juce::ValueTree&, int) { modelChanged (parent); }
void Engine::valueTreeChildOrderChanged (juce::ValueTree& parent, int, int) { modelChanged (parent); }

// ---- factory -----------------------------------------------------------------------------------
std::unique_ptr<EngineFacade> createEngine (juce::ValueTree project, juce::UndoManager& um, EngineOptions options)
{
    return std::make_unique<Engine> (std::move (project), um, options);
}
} // namespace syntra
