#pragma once

#include "ui/EffectEditor.h"

namespace syntra
{
class EffectWindows final : private juce::AsyncUpdater
{
public:
    EffectWindows (UiContext& context, juce::Component& owner);
    ~EffectWindows() override;

    std::function<bool (const juce::KeyPress&)> onKeyPressed;
    std::function<bool (bool)> onKeyStateChanged;

    void open (int insert, int slot);
    void setHidden (bool shouldHide);
    void setDialogOpen (bool isOpen);
    int getNumOpen() const;

private:
    class Window;

    void handleAsyncUpdate() override;
    void updateVisibility();

    UiContext& context;
    juce::Component& owner;
    std::vector<std::unique_ptr<Window>> windows;
    std::map<std::pair<int, int>, juce::Point<int>> positions;
    bool hidden = false;
    bool dialogOpen = false;
};
} // namespace syntra
