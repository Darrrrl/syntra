#pragma once

#include "ui/AutomationCurve.h"

namespace syntra
{
class AutomationProperties final : public ModelView
{
public:
    AutomationProperties (UiContext& context, const Clip& clip);
    ~AutomationProperties() override;

    std::function<void()> onClose;
    std::function<void()> onDelete;

    juce::Component& getCanvas();
    AutomationCurve::View getView() const;

    void paint (juce::Graphics& g) override;
    void resized() override;

private:
    class Canvas;

    void modelChanged() override;
    bool showsValue (const juce::ValueTree& tree, const juce::Identifier& property) const override;
    void showShapes();

    Clip clip;
    Automation automation;
    juce::Label name;
    juce::TextButton shapeButton;
    juce::TextButton deleteButton;
    std::unique_ptr<Canvas> canvas;
};
} // namespace syntra
