#pragma once
// TEMPORARY M0 window from Session A, to prove audio works. Session B owns src/ui and will replace it.

#include "engine/EngineFacade.h"
#include "model/Model.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <set>

namespace syntra
{
class MainComponent final : public juce::Component, private juce::Timer
{
public:
    MainComponent (EngineFacade&, Project&, juce::String previewChannelId);
    ~MainComponent() override;

    void paint (juce::Graphics&) override;
    bool keyPressed (const juce::KeyPress&) override;
    bool keyStateChanged (bool isKeyDown) override;

private:
    void timerCallback() override;
    static int noteForKey (int keyCode);

    EngineFacade& engine;
    Project& project;
    juce::String previewChannelId;
    std::set<int> heldKeys;
    float meterL = 0.0f, meterR = 0.0f;
};
} // namespace syntra
