#pragma once

#include "engine/BuiltinProcessor.h"
#include "ui/KeyboardCursor.h"
#include "ui/UiContext.h"

namespace syntra
{
struct ControlSpec
{
    juce::String id;
    juce::String label;
    juce::String hint;
};

struct SectionSpec
{
    juce::String title;
    std::vector<ControlSpec> controls;
    bool isEnvelope = false;
};

class ParameterHost
{
public:
    virtual ~ParameterHost() = default;
    virtual BuiltinProcessor* getProcessor() const = 0;
    virtual void beginChange (const juce::String& editName, bool continuesEdit) = 0;
    virtual void commitChange() = 0;
    virtual juce::String getTargetOwner() const = 0;
};

std::vector<SectionSpec> createGenericSections (const BuiltinProcessor& processor);

class ParameterSections final : public juce::Component
{
public:
    ParameterSections (UiContext& context, ParameterHost& host);
    ~ParameterSections() override;

    bool isEmpty() const;
    void clear();
    void build (BuiltinProcessor& processor, const std::vector<SectionSpec>& specs);
    void refresh();
    int arrange (int width);
    void addKeyTargets (juce::Component& owner, std::vector<KeyTarget>& targets);
    juce::Component* findControl (const juce::String& parameterId) const;

private:
    class Control;
    class KnobControl;
    class WaveControl;
    class ChoiceControl;
    class ToggleControl;
    class EnvelopeView;
    class Section;

    UiContext& context;
    ParameterHost& host;
    std::vector<std::unique_ptr<Section>> sections;
};
} // namespace syntra
