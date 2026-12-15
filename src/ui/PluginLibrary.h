#pragma once

#include "ui/Assets.h"

#include <juce_audio_processors/juce_audio_processors.h>

#include <atomic>

namespace syntra
{
class PluginLibrary final : public juce::ChangeBroadcaster,
                            private juce::Thread,
                            private juce::AsyncUpdater,
                            private juce::DeletedAtShutdown
{
public:
    struct Progress
    {
        int done = 0;
        int total = 0;
        juce::String file;
    };

    static PluginLibrary& getInstance();
    ~PluginLibrary() override;

    std::function<void()> onFinished;

    void scan (const juce::StringArray& extraFolders);
    void cancel();
    void shutDown();
    void retryFailed (const juce::StringArray& extraFolders);
    bool isScanning() const { return scanning; }
    Progress getProgress() const;

private:
    PluginLibrary();

    void run() override;
    void findPlugins();
    void handleAsyncUpdate() override;
    bool runOnMessageThread (std::function<void()> action) const;
    void showProgress (const Progress& newProgress);

    juce::StringArray folders;
    bool scanning = false;
    std::atomic<bool> completed{false};
    juce::CriticalSection lock;
    Progress progress;
    static PluginLibrary* instance;
};

std::vector<juce::PluginDescription> getPlugins();
std::vector<Asset> getPluginAssets (Asset::Kind kind);
void addPluginMenu (juce::PopupMenu& menu, Asset::Kind kind, std::function<void (const Asset&)> choose);

bool isPluginType (const juce::String& processorType);
juce::String getProcessorName (const juce::String& processorType);
} // namespace syntra
