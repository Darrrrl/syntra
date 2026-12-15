#include "engine/ProcessorRegistry.h"
#include "engine/TestToneInstrument.h"

#include <catch2/catch_test_macros.hpp>

using namespace syntra;

namespace
{
juce::AudioBuffer<float> renderTone (int blockSize, int totalSamples)
{
    TestToneInstrument tone;
    tone.prepareToPlay (48000.0, blockSize);
    juce::AudioBuffer<float> out (2, totalSamples);
    out.clear();

    juce::AudioBuffer<float> block (2, blockSize);
    juce::MidiBuffer midi;
    for (int pos = 0; pos < totalSamples; pos += blockSize)
    {
        const int n = std::min (blockSize, totalSamples - pos);
        juce::AudioBuffer<float> view (block.getArrayOfWritePointers(), 2, n);
        midi.clear();
        // note on at absolute sample 100, note off at 3000
        if (100 >= pos && 100 < pos + n)
            midi.addEvent (juce::MidiMessage::noteOn (1, 69, 0.8f), 100 - pos);
        if (3000 >= pos && 3000 < pos + n)
            midi.addEvent (juce::MidiMessage::noteOff (1, 69), 3000 - pos);
        tone.processBlock (view, midi);
        for (int ch = 0; ch < 2; ++ch)
            out.copyFrom (ch, pos, view, ch, 0, n);
    }
    return out;
}
} // namespace

TEST_CASE ("Registry creates core builtins", "[registry]")
{
    registerCoreBuiltins();
    REQUIRE (findBuiltin ("testtone") != nullptr);
    CHECK (createBuiltin ("testtone") != nullptr);
    CHECK (createBuiltin ("does-not-exist") == nullptr);
    CHECK (builtinTypeIdFrom ("builtin:testtone") == "testtone");
    CHECK (builtinTypeIdFrom ("plugin:VST3:/x.vst3:1") == "");
    CHECK (createProcessorForType ("builtin:testtone") != nullptr);
    CHECK (createProcessorForType ("plugin:VST3:/x.vst3:1") == nullptr);
}

TEST_CASE ("Test tone is silent before the note and sounds after it", "[dsp]")
{
    // note on at 100, off at 3000, default release 150 ms = 7200 samples -> silent after ~10200
    auto out = renderTone (64, 12000);
    CHECK (out.getMagnitude (0, 0, 100) == 0.0f);
    CHECK (out.getMagnitude (0, 100, 2000) > 0.05f);
    CHECK (out.getMagnitude (0, 11000, 1000) == 0.0f);
}

TEST_CASE ("Test tone output does not depend on block size", "[dsp]")
{
    const auto a = renderTone (1, 6000);
    const auto b = renderTone (64, 6000);
    const auto c = renderTone (4096, 6000);
    float maxDiff = 0.0f;
    for (int i = 0; i < 6000; ++i)
    {
        maxDiff = std::max (maxDiff, std::abs (a.getSample (0, i) - b.getSample (0, i)));
        maxDiff = std::max (maxDiff, std::abs (a.getSample (0, i) - c.getSample (0, i)));
    }
    CHECK (maxDiff < 1e-6f);
}

TEST_CASE ("Builtin processor state round trip", "[registry]")
{
    TestToneInstrument a;
    a.getParameterState().getParameter ("gain")->setValueNotifyingHost (0.9f);
    const auto encoded = encodeProcessorState (a);
    CHECK (encoded.isNotEmpty());

    TestToneInstrument b;
    REQUIRE (restoreProcessorState (b, encoded));
    CHECK (std::abs (b.getParameterState().getRawParameterValue ("gain")->load() - 0.9f) < 1e-4f);
    CHECK_FALSE (restoreProcessorState (b, ""));
}
