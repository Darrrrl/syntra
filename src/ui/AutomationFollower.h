#pragma once

#include "engine/EngineFacade.h"
#include "engine/Sequence.h"
#include "model/Model.h"

#include <map>
#include <optional>

namespace syntra
{
class AutomationFollower final : private juce::ValueTree::Listener
{
public:
    struct Listener
    {
        virtual ~Listener() = default;
        virtual void automationMoved() = 0;
    };

    explicit AutomationFollower (Project& project);
    ~AutomationFollower() override;

    void addListener (Listener* listener) { listeners.add (listener); }
    void removeListener (Listener* listener) { listeners.remove (listener); }

    void update (const TransportState& transport);
    bool isAutomated (const juce::String& target) const { return lanes.count (target) > 0; }
    std::optional<float> getValue (const juce::String& target) const;

private:
    void compile();
    void noteChange (const juce::ValueTree& tree);
    void valueTreePropertyChanged (juce::ValueTree& tree, const juce::Identifier& property) override;
    void valueTreeChildAdded (juce::ValueTree& parent, juce::ValueTree& child) override;
    void valueTreeChildRemoved (juce::ValueTree& parent, juce::ValueTree& child, int index) override;

    Project& project;
    juce::ValueTree state;
    std::map<juce::String, AutomationLane> lanes;
    std::optional<double> position;
    bool needsCompile = true;
    juce::ListenerList<Listener> listeners;
};
} // namespace syntra
