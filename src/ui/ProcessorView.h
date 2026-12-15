#pragma once

#include "ui/ProcessorEdit.h"

namespace syntra
{
class ProcessorView : public ModelView
{
public:
    ProcessorView (UiContext& c, ProcessorPlace p) : ModelView (c), place (std::move (p)) {}

    std::function<void()> onRemoved;
    std::function<void()> onTitleChanged;
    std::function<void()> onSizeNeeded;

    const ProcessorPlace& getPlace() const { return place; }
    virtual juce::String getTitle() const = 0;
    virtual juce::Rectangle<int> getPreferredSize() = 0;
    virtual juce::Rectangle<int> getSmallestSize() = 0;
    virtual bool isResizable() const { return true; }
    virtual bool shows (const juce::String& processorType) const = 0;
    virtual void stepKeyCursor (int offset) { juce::ignoreUnused (offset); }
    virtual void aboutToClose() {}

protected:
    const ProcessorPlace place;
};
} // namespace syntra
