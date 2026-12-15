#pragma once
// Internal to Session A. The audio-thread side of the engine, independent of any audio device,
// so it can be driven by a device callback, the CLI renderer or tests.

#include "engine/BuiltinProcessor.h"
#include "engine/EngineFacade.h"
#include "engine/SpscQueue.h"

#include <atomic>
#include <memory>
#include <vector>

namespace syntra
{
/** Everything the audio thread needs for one configuration of the project.
    Built on the message thread, immutable while the audio thread uses it, deleted on the message thread. */
struct RenderSnapshot
{
    struct ChannelRender
    {
        juce::int64 idHash = 0;
        std::shared_ptr<juce::AudioProcessor> processor; // keeps the processor alive while in use
        float gainL = 1.0f, gainR = 1.0f;
        bool muted = false;
        int insert = 0;
        juce::AudioBuffer<float> scratch; // preallocated to maxBlockSize
        juce::MidiBuffer midi;            // preallocated
    };

    double sampleRate = 48000.0;
    int maxBlockSize = 512;
    float masterGain = 1.0f;
    double bpm = 130.0;
    std::vector<ChannelRender> channels;
};

/** Commands sent from the message thread to the audio thread. Plain data, no allocation. */
struct EngineCommand
{
    enum class Type
    {
        NoteOn,
        NoteOff,
        AllNotesOff,
        Play,
        Stop,
        SetPosition,
        SetLoop,
        SetMode
    };

    Type type = Type::NoteOn;
    juce::int64 channelHash = 0;
    int key = 0;
    float velocity = 0.0f;
    juce::int64 a = 0, b = 0;
};

class Renderer
{
public:
    static constexpr int kMaxInserts = 128;

    Renderer();
    ~Renderer();

    // ---- message thread ------------------------------------------------------------------------
    /** Publishes a snapshot. The audio thread picks it up at the start of its next block. */
    void publish (std::unique_ptr<RenderSnapshot>);
    /** Deletes snapshots the audio thread has finished with. Call regularly (timer). */
    void collectGarbage();
    bool pushCommand (const EngineCommand&) noexcept;

    // ---- device / config (not real-time) -------------------------------------------------------
    void setDeviceConfig (double sampleRate, int maxBlockSize) noexcept;
    double getSampleRate() const noexcept { return deviceSampleRate.load(); }
    int getMaxBlockSize() const noexcept { return deviceMaxBlock.load(); }

    // ---- audio thread --------------------------------------------------------------------------
    /** Renders numSamples into `output` (2 channels). Real-time safe. */
    void process (float* const* output, int numOutputChannels, int numSamples) noexcept SYNTRA_NONBLOCKING;

    // ---- any thread ----------------------------------------------------------------------------
    TransportState getTransportState() const noexcept;
    MeterReading readMeter (int insert) const noexcept;
    bool isOutputActive() const noexcept { return outputActive.load(); }

private:
    void processChunk (float* const* output, int numOutputChannels, int offset, int numSamples) noexcept;
    void handleCommand (const EngineCommand&) noexcept;
    void sendAllNotesOff() noexcept;
    void updateMeter (int insert, const float* l, const float* r, int numSamples) noexcept;

    std::atomic<RenderSnapshot*> pending{nullptr};
    RenderSnapshot* current = nullptr; // audio thread only
    SpscQueue<RenderSnapshot*, 64> retired;
    std::vector<RenderSnapshot*> retiredOverflow; // message thread only
    SpscQueue<EngineCommand, 1024> commands;

    std::atomic<double> deviceSampleRate{48000.0};
    std::atomic<int> deviceMaxBlock{512};

    // transport (written by the audio thread, read anywhere)
    std::atomic<bool> playing{false};
    std::atomic<juce::int64> tick{0};
    std::atomic<double> bpm{130.0};
    std::atomic<int> mode{0};
    std::atomic<juce::int64> loopStart{0}, loopEnd{0};
    double tickFraction = 0.0; // audio thread only
    std::atomic<bool> outputActive{false};

    struct MeterAtoms
    {
        std::atomic<float> peakL{0.0f}, peakR{0.0f}, rmsL{0.0f}, rmsR{0.0f};
    };
    mutable std::array<MeterAtoms, kMaxInserts> meters;

    JUCE_DECLARE_NON_COPYABLE (Renderer)
};
} // namespace syntra
