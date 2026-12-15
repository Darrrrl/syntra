#include "engine/Engine.h"
#include "instruments/Instruments.h"
#include "ui/AudioInputs.h"
#include "ui/DemoProject.h"
#include "ui/LiveTakes.h"
#include "ui/Preferences.h"

#include <catch2/catch_test_macros.hpp>

using namespace syntra;

namespace
{
struct InputFixture
{
    InputFixture()
    {
        registerCoreBuiltins();
        registerInstrumentBuiltins();
        RecordingOptions options;
        options.countInBars = 0;
        options.metronome = false;
        context.recording.setOptions (options);
    }

    void render()
    {
        juce::AudioBuffer<float> buffer (2, 512);
        engine.renderOffline (buffer);
    }

    std::unique_ptr<Project> project = createDemoProject();
    Engine engine{project->getState(), project->getUndoManager(), EngineOptions{false, 48000.0, 512}};
    UiContext context{*project, engine};
};
} // namespace

TEST_CASE ("Inputs are offered as pairs and single channels", "[ui][inputs]")
{
    CHECK (getInputChoices (0).empty());
    CHECK (getInputChoices (1).size() == 1);
    const std::vector<InputChoice> choices = getInputChoices (4);
    REQUIRE (choices.size() == 6);
    CHECK (choices[0].value.isEmpty());
    CHECK (choices[1].value == "3-4");
    CHECK (choices[2].value == "1");
    CHECK (choices[5].value == "4");
    CHECK (describeInput ({}) == choices[0].name);
    for (const InputChoice& choice : choices)
    {
        const InputChannels channels = InputChannels::parse (choice.value);
        CHECK ((channels.right >= 0) == choice.isPair);
    }
}

TEST_CASE ("Arming warns about speakers once", "[ui][inputs]")
{
    InputFixture ui;
    int questions = 0;
    int answer = 0;
    ui.context.showMessage = [&questions, &answer] (const juce::MessageBoxOptions&, std::function<void (int)> onResult)
    {
        ++questions;
        onResult (answer);
    };
    toggleInsertArmed (ui.context, 1);
    CHECK (questions == 1);
    CHECK_FALSE (hasArmedInsert (*ui.project));

    answer = 1;
    toggleInsertArmed (ui.context, 1);
    CHECK (ui.context.knowsMonitoring);
    CHECK (hasArmedInsert (*ui.project));

    toggleInsertArmed (ui.context, 1);
    CHECK_FALSE (hasArmedInsert (*ui.project));

    answer = 0;
    questions = 0;
    toggleInsertArmed (ui.context, 1);
    CHECK (questions == 1);
    CHECK (hasArmedInsert (*ui.project));
    ui.project->getUndoManager().undo();
    CHECK_FALSE (hasArmedInsert (*ui.project));
}

TEST_CASE ("Recording sound plays the song and shows the take", "[ui][inputs]")
{
    InputFixture ui;
    ui.project->getInsert (2).setArmed (true, nullptr);
    ui.context.setPlayMode (PlayMode::Pattern);
    ui.engine.rebuildNow();
    ui.render();
    LiveTakes takes (ui.context);
    CHECK_FALSE (takes.update());

    ui.context.toggleRecording();
    ui.context.togglePlay();
    ui.render();
    REQUIRE (ui.engine.getTransportState().mode == PlayMode::Song);
    CHECK (takes.update());
    REQUIRE (takes.getTakes().size() == 1);
    const LiveTakes::Take take = takes.getTakes().front();
    CHECK (take.insert == 2);
    for (const Clip& clip : ui.project->getClips())
    {
        const bool overlaps =
            clip.getStart() < takes.getStart() + takes.getLength() && clip.getStart() + clip.getLength() > takes.getStart();
        CHECK_FALSE ((overlaps && clip.getTrack() == take.track));
    }

    ui.context.rewind();
    ui.render();
    CHECK (takes.update());
    CHECK_FALSE (takes.isRunning());
    CHECK (takes.getTakes().empty());
}

TEST_CASE ("The headphone hint is remembered", "[ui][inputs]")
{
    const juce::TemporaryFile file (".settings");
    juce::PropertiesFile properties (file.getFile(), juce::PropertiesFile::Options());
    Preferences preferences;
    CHECK_FALSE (Preferences::load (properties).knowsMonitoring);
    preferences.knowsMonitoring = true;
    preferences.store (properties);
    CHECK (Preferences::load (properties).knowsMonitoring);
}
