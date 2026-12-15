#pragma once
// Plugin discovery and creation. M0: empty format list. M4 adds VST3, LV2, CLAP and out-of-process scanning.

#include <juce_audio_processors/juce_audio_processors.h>

namespace syntra
{
class PluginManager
{
public:
    PluginManager();

    juce::AudioPluginFormatManager& getFormatManager() noexcept { return formatManager; }
    juce::KnownPluginList& getKnownPluginList() noexcept { return knownPlugins; }

private:
    juce::AudioPluginFormatManager formatManager;
    juce::KnownPluginList knownPlugins;

    JUCE_DECLARE_NON_COPYABLE (PluginManager)
};
} // namespace syntra
