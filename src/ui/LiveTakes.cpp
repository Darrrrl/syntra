#include "ui/LiveTakes.h"

#include "ui/AudioInputs.h"

namespace syntra
{
namespace
{
    constexpr float kTitleHeight = 14.0f;
    constexpr juce::int64 kLevelTicks = kPpq / LiveTakes::kLevelsPerBeat;
} // namespace

bool LiveTakes::update()
{
    const TransportState transport = context.engine.getTransportState();
    const bool shouldRun = transport.playing && transport.mode == PlayMode::Song && context.recording.isArmed() &&
                           (running || hasArmedInsert (context.project));
    if (!shouldRun)
    {
        takes.clear();
        return std::exchange (running, false);
    }
    if (!running)
    {
        begin (transport.tick);
    }

    const size_t count = static_cast<size_t> ((juce::Time::getMillisecondCounter() - startedAt) * context.project.getBpm() / 60000.0 *
                                              static_cast<double> (kLevelsPerBeat)) +
                         1;
    bool grew = false;
    for (Take& take : takes)
    {
        const MeterReading meter = context.getMeter (take.insert);
        const float level = juce::jmin (1.0f, juce::jmax (meter.peakL, meter.peakR));
        if (take.levels.size() < count)
        {
            take.levels.resize (count, level);
            grew = true;
        }
        take.levels.back() = juce::jmax (take.levels.back(), level);
    }
    if (grew)
    {
        placeOnFreeTracks();
    }
    return grew;
}

void LiveTakes::begin (juce::int64 tick)
{
    running = true;
    start = tick;
    startedAt = juce::Time::getMillisecondCounter();
    takes.clear();
    for (const MixerInsert& insert : context.project.getInserts())
    {
        if (insert.isArmed() && insert.getIndex() != 0)
        {
            takes.push_back ({insert.getIndex(), 0, {}});
        }
    }
}

juce::int64 LiveTakes::getLength() const
{
    return takes.empty() ? 0 : static_cast<juce::int64> (takes.front().levels.size()) * kLevelTicks;
}

void LiveTakes::placeOnFreeTracks()
{
    std::set<int> used;
    for (const Clip& clip : context.project.getClips())
    {
        if (clip.getStart() < start + getLength() && clip.getStart() + clip.getLength() > start)
        {
            used.insert (clip.getTrack());
        }
    }

    int track = 0;
    for (Take& take : takes)
    {
        while (used.count (track) > 0)
        {
            ++track;
        }
        take.track = track;
        ++track;
    }
}

void LiveTakes::paint (juce::Graphics& g, const Take& take, juce::Rectangle<float> area, juce::Colour colour, juce::Colour text)
{
    g.setColour (colour.withAlpha (0.28f));
    g.fillRoundedRectangle (area, 3.0f);
    const juce::Rectangle<float> body = area.withTrimmedTop (kTitleHeight).reduced (0.0f, 2.0f);
    const float width = area.getWidth() / static_cast<float> (juce::jmax (static_cast<size_t> (1), take.levels.size()));
    g.setColour (colour);
    for (size_t i = 0; i < take.levels.size(); ++i)
    {
        const float height = juce::jmax (1.0f, take.levels[i] * body.getHeight());
        g.fillRect (body.getX() + static_cast<float> (i) * width, body.getCentreY() - height * 0.5f, juce::jmax (0.5f, width - 0.5f),
                    height);
    }
    g.drawRoundedRectangle (area, 3.0f, 1.2f);
    g.setColour (text);
    g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
    g.drawText (TRANS ("Recording"), area.withHeight (kTitleHeight).reduced (5.0f, 0.0f), juce::Justification::centredLeft);
}
} // namespace syntra
