#include "ui/AudioInputs.h"

namespace syntra
{
namespace
{
    constexpr int kConfirmed = 1;
    const juce::String kSingleInput ("1");

    void showMissingInput (UiContext& context)
    {
        if (context.showMessage == nullptr)
            return;

        context.showMessage (juce::MessageBoxOptions()
                                 .withIconType (juce::MessageBoxIconType::WarningIcon)
                                 .withTitle (TRANS ("No microphone found"))
                                 .withMessage (TRANS ("Connect a microphone or an audio interface and choose it as the input in the audio "
                                                      "settings."))
                                 .withButton (juce::MessageBoxButtonOptions (TRANS ("Close"), 0))
                                 .withButton (juce::MessageBoxButtonOptions (TRANS ("Audio settings"), kConfirmed)),
                             [show = context.showAudioSettings] (int result)
                             {
                                 if (result == kConfirmed)
                                 {
                                     juce::NullCheckedInvocation::invoke (show);
                                 }
                             });
    }

    void armInsert (UiContext& context, int insertIndex)
    {
        MixerInsert insert = context.project.getInsert (insertIndex);
        if (!insert.isValid())
            return;

        juce::AudioDeviceManager& devices = context.engine.getDeviceManager();
        const bool hasInput = openInputs (devices);
        juce::UndoManager* undo = context.beginEdit (TRANS ("Arm insert"));
        if (countOpenInputs (devices) == 1 && insert.getInputDevice().isEmpty())
        {
            insert.setInputDevice (kSingleInput, undo);
        }
        insert.setArmed (true, undo);
        if (!hasInput)
        {
            showMissingInput (context);
        }
    }
} // namespace

std::vector<InputChoice> getInputChoices (int numInputs)
{
    std::vector<InputChoice> choices;
    for (int first = 1; first < numInputs; first += 2)
    {
        const juce::String value = juce::String (first) + "-" + juce::String (first + 1);
        choices.push_back ({first == 1 ? juce::String() : value, describeInput (value), true});
    }
    for (int input = 1; input <= numInputs; ++input)
    {
        choices.push_back ({juce::String (input), describeInput (juce::String (input)), false});
    }
    return choices;
}

int countOpenInputs (juce::AudioDeviceManager& devices)
{
    const juce::AudioIODevice* device = devices.getCurrentAudioDevice();
    return device == nullptr ? 0 : device->getActiveInputChannels().countNumberOfSetBits();
}

bool openInputs (juce::AudioDeviceManager& devices)
{
    juce::AudioIODeviceType* type = devices.getCurrentDeviceTypeObject();
    if (countOpenInputs (devices) > 0)
        return true;
    if (devices.getCurrentAudioDevice() == nullptr || type == nullptr)
        return false;

    const juce::AudioDeviceManager::AudioDeviceSetup previous = devices.getAudioDeviceSetup();
    juce::AudioDeviceManager::AudioDeviceSetup setup = previous;
    const juce::StringArray names = type->getDeviceNames (true);
    if (names.isEmpty())
        return false;

    setup.useDefaultInputChannels = true;
    setup.inputDeviceName =
        type->hasSeparateInputsAndOutputs() ? names[juce::jmax (0, type->getDefaultDeviceIndex (true))] : setup.outputDeviceName;
    const juce::String error = devices.setAudioDeviceSetup (setup, true);
    if (error.isEmpty() && countOpenInputs (devices) > 0)
        return true;

    devices.setAudioDeviceSetup (previous, true);
    return false;
}

juce::String describeInput (const juce::String& value)
{
    const juce::String shown = value.isEmpty() ? juce::String ("1-2") : value;
    return (shown.contains ("-") ? TRANS ("Stereo %1") : TRANS ("Mono %1")).replace ("%1", shown);
}

bool hasArmedInsert (const Project& project)
{
    const std::vector<MixerInsert> inserts = project.getInserts();
    return std::any_of (inserts.begin(), inserts.end(),
                        [] (const MixerInsert& insert) { return insert.getIndex() != 0 && insert.isArmed(); });
}

void toggleInsertArmed (UiContext& context, int insertIndex)
{
    MixerInsert insert = context.project.getInsert (insertIndex);
    if (!insert.isValid())
        return;
    if (insert.isArmed())
    {
        insert.setArmed (false, context.beginEdit (TRANS ("Arm insert")));
        return;
    }
    if (context.knowsMonitoring || context.showMessage == nullptr)
    {
        armInsert (context, insertIndex);
        return;
    }

    const juce::WeakReference<UiContext> target (&context);
    context.showMessage (
        juce::MessageBoxOptions()
            .withIconType (juce::MessageBoxIconType::InfoIcon)
            .withTitle (TRANS ("Put on headphones first"))
            .withMessage (TRANS ("While a mixer track is armed you hear your microphone. With speakers this can howl loudly, so "
                                 "use headphones.\n\nThen press record and play: your recording appears in the playlist."))
            .withButton (juce::MessageBoxButtonOptions (TRANS ("Cancel"), 0))
            .withButton (juce::MessageBoxButtonOptions (TRANS ("Arm"), kConfirmed)),
        [target, insertIndex] (int result)
        {
            if (result != kConfirmed || target == nullptr)
                return;

            target->knowsMonitoring = true;
            juce::NullCheckedInvocation::invoke (target->optionsChanged);
            armInsert (*target, insertIndex);
        });
}

void showInputMenu (UiContext& context, int insertIndex, juce::Component& owner, juce::Rectangle<int> area)
{
    juce::AudioDeviceManager& devices = context.engine.getDeviceManager();
    openInputs (devices);
    const MixerInsert insert = context.project.getInsert (insertIndex);
    const juce::WeakReference<UiContext> target (&context);

    juce::PopupMenu menu;
    std::optional<bool> section;
    for (const InputChoice& choice : getInputChoices (countOpenInputs (devices)))
    {
        if (section != choice.isPair)
        {
            menu.addSectionHeader (choice.isPair ? TRANS ("Both sides") : TRANS ("One microphone or instrument"));
            section = choice.isPair;
        }
        menu.addItem (choice.name, true, insert.getInputDevice() == choice.value,
                      [target, insertIndex, value = choice.value]
                      {
                          if (target != nullptr)
                          {
                              target->project.getInsert (insertIndex).setInputDevice (value, target->beginEdit (TRANS ("Choose input")));
                          }
                      });
    }
    if (!section.has_value())
    {
        menu.addItem (TRANS ("No microphone found"), false, false, nullptr);
    }
    menu.addSeparator();
    menu.addItem (TRANS ("Arm for recording"), true, insert.isArmed(),
                  [target, insertIndex]
                  {
                      if (target != nullptr)
                      {
                          toggleInsertArmed (*target, insertIndex);
                      }
                  });
    menu.addItem (TRANS ("Audio settings") + "...", [show = context.showAudioSettings] { juce::NullCheckedInvocation::invoke (show); });
    menu.showMenuAsync (juce::PopupMenu::Options()
                            .withTargetScreenArea (owner.localAreaToGlobal (area))
                            .withParentComponent (owner.getTopLevelComponent()));
}
} // namespace syntra
