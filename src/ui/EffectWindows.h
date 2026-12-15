#pragma once

#include "ui/ProcessorView.h"

namespace syntra
{
class EffectWindows final : private juce::AsyncUpdater
{
public:
    EffectWindows (UiContext& context, juce::Component& owner);
    ~EffectWindows() override;

    std::function<bool (const juce::KeyPress&)> onKeyPressed;
    std::function<bool (bool)> onKeyStateChanged;

    void open (const ProcessorPlace& place);
    void setHidden (bool shouldHide);
    void setDialogOpen (bool isOpen);
    int getNumOpen() const;

private:
    class Window;

    void handleAsyncUpdate() override;
    void show (const ProcessorPlace& place, const juce::String& type);
    void updateVisibility();
    juce::String getProcessorType (const ProcessorPlace& place) const;

    UiContext& context;
    juce::Component& owner;
    std::vector<std::unique_ptr<Window>> windows;
    std::map<ProcessorPlace, juce::Point<int>> positions;
    bool hidden = false;
    bool dialogOpen = false;

    JUCE_DECLARE_WEAK_REFERENCEABLE (EffectWindows)
};
} // namespace syntra
