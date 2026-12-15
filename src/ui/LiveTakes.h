#pragma once

#include "ui/UiContext.h"

namespace syntra
{
class LiveTakes final
{
public:
    static constexpr int kLevelsPerBeat = 8;

    struct Take
    {
        int insert = 0;
        int track = 0;
        std::vector<float> levels;
    };

    explicit LiveTakes (UiContext& c) : context (c) {}

    bool update();
    bool isRunning() const { return running; }
    juce::int64 getStart() const { return start; }
    juce::int64 getLength() const;
    const std::vector<Take>& getTakes() const { return takes; }

    static void paint (juce::Graphics& g, const Take& take, juce::Rectangle<float> area, juce::Colour colour, juce::Colour text);

private:
    void begin (juce::int64 tick);
    void placeOnFreeTracks();

    UiContext& context;
    bool running = false;
    juce::int64 start = 0;
    juce::uint32 startedAt = 0;
    std::vector<Take> takes;
};
} // namespace syntra
