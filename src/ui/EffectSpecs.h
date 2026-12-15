#pragma once

#include "ui/ParameterControls.h"

namespace syntra
{
struct EffectPreset
{
    juce::String name;
    std::vector<std::pair<juce::String, float>> values;
};

juce::String getEqBandId (int band, const char* parameter);
std::vector<SectionSpec> getEffectSections (const juce::String& typeId, int eqBand = 0);
const std::vector<EffectPreset>& getEffectPresets (const juce::String& typeId);
void applyEffectPreset (BuiltinProcessor& processor, const EffectPreset& preset);
int findMatchingPreset (const BuiltinProcessor& processor, const std::vector<EffectPreset>& presets);

float getPlainValue (BuiltinProcessor& processor, const juce::String& parameterId);
void setPlainValue (BuiltinProcessor& processor, const juce::String& parameterId, float value);
} // namespace syntra
