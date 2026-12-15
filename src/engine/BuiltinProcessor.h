#pragma once
// CONTRACT FILE: base class for all built-in instruments, effects and MIDI FX (docs/PLAN.md §5.3).
//
// Rules:
//  - Parameter IDs are permanent. Never rename one; only add new ones.
//  - processBlock must be real-time safe: no allocation, locks, I/O or logging.
//  - Must work with any block size 1..4096 and sample rates 44.1–192 kHz.
//  - Return nullptr from createEditor() (the default) to get the generic knob editor.

#include "engine/ProcessorRegistry.h"

#include <juce_audio_processors/juce_audio_processors.h>

#if defined(__clang__) && defined(__has_cpp_attribute)
    #if __has_cpp_attribute(clang::nonblocking)
        #define SYNTRA_NONBLOCKING [[clang::nonblocking]]
    #endif
#endif
#ifndef SYNTRA_NONBLOCKING
    #define SYNTRA_NONBLOCKING
#endif

namespace syntra
{
class BuiltinProcessor : public juce::AudioProcessor
{
public:
    BuiltinProcessor (juce::String typeId, ProcessorKind kind, const BusesProperties& buses,
                      juce::AudioProcessorValueTreeState::ParameterLayout layout);

    const juce::String& getTypeId() const noexcept { return typeId; }
    ProcessorKind getKind() const noexcept { return kind; }
    juce::AudioProcessorValueTreeState& getParameterState() noexcept { return apvts; }

    /** Default buses: instruments = stereo out; effects = stereo in/out; MIDI FX = no audio. */
    static BusesProperties defaultBuses (ProcessorKind);

    // ---- juce::AudioProcessor boilerplate
    const juce::String getName() const override;
    bool acceptsMidi() const override { return kind != ProcessorKind::Effect; }
    bool producesMidi() const override { return kind == ProcessorKind::MidiFx; }
    bool isMidiEffect() const override { return kind == ProcessorKind::MidiFx; }
    double getTailLengthSeconds() const override { return 0.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    bool hasEditor() const override { return false; }
    juce::AudioProcessorEditor* createEditor() override { return nullptr; }
    bool isBusesLayoutSupported (const BusesLayout&) const override;

    /** State = APVTS parameters + whatever saveExtraState writes (sample paths, etc.). */
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

protected:
    /** Override to store non-parameter state (message thread). */
    virtual void saveExtraState (juce::ValueTree& extra) { juce::ignoreUnused (extra); }
    virtual void loadExtraState (const juce::ValueTree& extra) { juce::ignoreUnused (extra); }

    juce::AudioProcessorValueTreeState apvts;

private:
    juce::String typeId;
    ProcessorKind kind;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BuiltinProcessor)
};

/** Base64 helpers for storing processor state in the model (processorState property). */
juce::String encodeProcessorState (juce::AudioProcessor&);
bool restoreProcessorState (juce::AudioProcessor&, const juce::String& base64);
} // namespace syntra
