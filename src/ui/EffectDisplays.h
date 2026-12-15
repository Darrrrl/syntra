#pragma once

#include "ui/ParameterControls.h"

namespace syntra
{
class EffectDisplay : public juce::Component
{
public:
    explicit EffectDisplay (ParameterHost& h) : host (h) {}

    std::function<void (int)> onHandleSelected;

    void refresh();
    virtual int getPreferredHeight() const { return 130; }
    virtual void addKeyTargets (juce::Component& owner, std::vector<KeyTarget>& targets) { juce::ignoreUnused (owner, targets); }

protected:
    virtual bool advance (BuiltinProcessor& processor)
    {
        juce::ignoreUnused (processor);
        return false;
    }

    juce::Rectangle<float> paintFrame (juce::Graphics& g) const;

    ParameterHost& host;

private:
    std::vector<float> shownValues;
};

std::unique_ptr<EffectDisplay> createEffectDisplay (const juce::String& typeId, UiContext& context, ParameterHost& host);

class ResponseDisplay : public EffectDisplay
{
public:
    struct Range
    {
        double lowestDb;
        double highestDb;
    };

    ResponseDisplay (ParameterHost& host, Range range);

    void paint (juce::Graphics& g) override;
    void mouseMove (const juce::MouseEvent& event) override;
    void mouseExit (const juce::MouseEvent& event) override;
    void mouseDown (const juce::MouseEvent& event) override;
    void mouseDrag (const juce::MouseEvent& event) override;
    void mouseUp (const juce::MouseEvent& event) override;
    void mouseDoubleClick (const juce::MouseEvent& event) override;
    void mouseWheelMove (const juce::MouseEvent& event, const juce::MouseWheelDetails& wheel) override;
    void addKeyTargets (juce::Component& owner, std::vector<KeyTarget>& targets) override;
    int getPreferredHeight() const override { return 230; }

    struct Handle
    {
        double frequency = 1000.0;
        double db = 0.0;
        bool active = true;
        juce::String text;
    };

    virtual int getNumHandles() const = 0;
    virtual Handle getHandle (BuiltinProcessor& processor, int index) const = 0;
    juce::Point<float> getHandlePosition (int index) const;
    juce::Point<float> getPosition (double frequency, double db) const;

protected:
    virtual std::function<double (double)> createResponse (BuiltinProcessor& processor) const = 0;
    virtual void moveHandle (BuiltinProcessor& processor, int index, double frequency, double db) = 0;
    virtual void resetHandle (BuiltinProcessor& processor, int index) = 0;
    virtual void changeWidth (BuiltinProcessor& processor, int index, float steps) = 0;
    virtual void showHandleMenu (int index) { juce::ignoreUnused (index); }
    virtual int findFreeHandle (BuiltinProcessor& processor, double frequency) const
    {
        juce::ignoreUnused (processor, frequency);
        return -1;
    }
    virtual juce::Colour getHandleColour (int index) const
    {
        juce::ignoreUnused (index);
        return findColour (themeAccent);
    }

    void select (int index);

private:
    juce::Rectangle<float> getPlotArea() const;
    double getFrequencyAt (float x) const;
    double getDbAt (float y) const;
    int findHandleAt (juce::Point<float> position) const;
    void setHovered (int index);
    void moveTo (int index, juce::Point<float> position, const juce::ModifierKeys& mods);
    void paintGrid (juce::Graphics& g, juce::Rectangle<float> area) const;
    void paintHandles (juce::Graphics& g, BuiltinProcessor& processor) const;

    Range range;
    int selected = 0;
    int hovered = -1;
    int dragged = -1;
    bool changing = false;
    juce::Point<float> dragPosition;
    juce::Point<float> lastMouse;
    juce::uint32 lastWheelTime = 0;
};
} // namespace syntra
