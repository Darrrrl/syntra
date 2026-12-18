#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace syntra
{
// Only the visible tab owns the process-wide menu on macOS.
class ApplicationMenu : public juce::MenuBarModel
{
protected:
    ~ApplicationMenu() override
    {
#if JUCE_MAC
        if (getMacMainMenu() == this)
            setMacMainMenu (nullptr);
#endif
    }

    void activateMenu()
    {
#if JUCE_MAC
        setMacMainMenu (this);
#endif
    }

    void layoutMenu (juce::Component& parent, juce::Rectangle<int>& area)
    {
#if JUCE_MAC
        juce::ignoreUnused (parent, area);
#else
        if (bar == nullptr)
        {
            bar = std::make_unique<juce::MenuBarComponent> (this);
            parent.addAndMakeVisible (*bar);
        }
        bar->setBounds (area.removeFromTop (36));
#endif
    }

private:
#if ! JUCE_MAC
    std::unique_ptr<juce::MenuBarComponent> bar;
#endif
};
} // namespace syntra
