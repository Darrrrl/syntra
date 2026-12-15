#include "ui/AutomationFollower.h"

namespace syntra
{
AutomationFollower::AutomationFollower (Project& p) : project (p), state (p.getState()) { state.addListener (this); }

AutomationFollower::~AutomationFollower() { state.removeListener (this); }

void AutomationFollower::update (const TransportState& transport)
{
    const bool changed = std::exchange (needsCompile, false);
    if (changed)
    {
        compile();
    }

    const bool plays = transport.playing && transport.mode == PlayMode::Song;
    const std::optional<double> previous = std::exchange (position, plays ? std::optional<double> (transport.tick) : std::nullopt);
    if (changed || (!lanes.empty() && previous != position))
    {
        listeners.call ([] (Listener& listener) { listener.automationMoved(); });
    }
}

std::optional<float> AutomationFollower::getValue (const juce::String& target) const
{
    const std::map<juce::String, AutomationLane>::const_iterator lane = lanes.find (target);
    float value = 0.0f;
    if (!position.has_value() || lane == lanes.end() || !lane->second.valueAt (*position, value))
        return std::nullopt;

    return value;
}

void AutomationFollower::compile()
{
    lanes.clear();
    const std::vector<Clip> clips = project.getClips();
    for (const Automation& automation : project.getAutomations())
    {
        AutomationLane lane = compileAutomation (automation, clips);
        if (!lane.segments.empty())
        {
            lanes[automation.getTarget()] = std::move (lane);
        }
    }
}

void AutomationFollower::noteChange (const juce::ValueTree& tree)
{
    const bool matters = tree.hasType (ids::POINT) || tree.hasType (ids::AUTOMATION) || tree.hasType (ids::AUTOMATIONS) ||
                         (tree.hasType (ids::CLIP) && tree[ids::kind] == "automation");
    needsCompile = needsCompile || matters;
}

void AutomationFollower::valueTreePropertyChanged (juce::ValueTree& tree, const juce::Identifier&) { noteChange (tree); }

void AutomationFollower::valueTreeChildAdded (juce::ValueTree& parent, juce::ValueTree& child)
{
    noteChange (parent);
    noteChange (child);
}

void AutomationFollower::valueTreeChildRemoved (juce::ValueTree& parent, juce::ValueTree& child, int)
{
    valueTreeChildAdded (parent, child);
}
} // namespace syntra
