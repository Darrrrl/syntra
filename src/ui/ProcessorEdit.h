#pragma once

#include "engine/BuiltinProcessor.h"
#include "ui/UiContext.h"

namespace syntra
{
struct ProcessorPlace
{
    juce::String channelId;
    int insert = -1;
    int slot = -1;
};

void changeProcessorState (UiContext& context, const ProcessorPlace& place, const juce::String& before, const juce::String& after,
                           juce::UndoManager* undo);
void changeProcessorState (UiContext& context, const juce::String& channelId, const juce::String& before, const juce::String& after,
                           juce::UndoManager* undo);
juce::String formatParameter (const juce::RangedAudioParameter& parameter, float normalised);
} // namespace syntra
