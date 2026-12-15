#include "engine/Engine.h"
#include "engine/TestToneInstrument.h"
#include "model/Model.h"

#include <catch2/catch_test_macros.hpp>

using namespace syntra;

namespace
{
EngineOptions offline() { return {false, 48000.0, 512}; }

float renderPeak (Engine& e, int samples)
{
    juce::AudioBuffer<float> out (2, samples);
    out.clear();
    e.renderOffline (out);
    return out.getMagnitude (0, samples);
}
} // namespace

TEST_CASE ("Engine plays a model channel and follows model changes", "[engine]")
{
    registerCoreBuiltins();
    auto project = Project::createDefault();
    auto ch = project->addChannel ("Tone", "builtin:testtone", nullptr);

    Engine engine (project->getState(), project->getUndoManager(), offline());
    REQUIRE (engine.getChannelProcessor (ch.getId()) != nullptr);

    renderPeak (engine, 64); // picks up the snapshot
    engine.previewNote (ch.getId(), 69, 1.0f, true);
    CHECK (renderPeak (engine, 4096) > 0.05f);

    ch.setMuted (true, nullptr);
    engine.rebuildNow();
    CHECK (renderPeak (engine, 4096) == 0.0f);

    ch.setMuted (false, nullptr);
    project->setMasterVolume (0.0f, nullptr);
    engine.rebuildNow();
    CHECK (renderPeak (engine, 4096) == 0.0f);
}

TEST_CASE ("Engine creates and drops processors with the model", "[engine]")
{
    registerCoreBuiltins();
    auto project = Project::createDefault();
    Engine engine (project->getState(), project->getUndoManager(), offline());

    auto& um = project->getUndoManager();
    um.beginNewTransaction();
    auto ch = project->addChannel ("Tone", "builtin:testtone", &um);
    engine.rebuildNow();
    auto* proc = engine.getChannelProcessor (ch.getId());
    REQUIRE (proc != nullptr);
    CHECK (proc->getName() == "Test Tone");

    um.undo();
    engine.rebuildNow();
    CHECK (engine.getChannelProcessor (ch.getId()) == nullptr);
}

TEST_CASE ("Engine restores processor state from the model", "[engine]")
{
    registerCoreBuiltins();
    TestToneInstrument source;
    source.getParameterState().getParameter ("gain")->setValueNotifyingHost (0.25f);

    auto project = Project::createDefault();
    auto ch = project->addChannel ("Tone", "builtin:testtone", nullptr);
    ch.setProcessorState (encodeProcessorState (source), nullptr);

    Engine engine (project->getState(), project->getUndoManager(), offline());
    auto* tone = dynamic_cast<TestToneInstrument*> (engine.getChannelProcessor (ch.getId()));
    REQUIRE (tone != nullptr);
    CHECK (std::abs (tone->getParameterState().getRawParameterValue ("gain")->load() - 0.25f) < 1e-4f);
}

TEST_CASE ("Fake engine behaves like an engine for the UI", "[engine]")
{
    registerCoreBuiltins();
    auto project = Project::createDefault();
    auto ch = project->addChannel ("Tone", "builtin:testtone", nullptr);
    auto fake = createFakeEngine (project->getState());

    CHECK_FALSE (fake->getTransportState().playing);
    fake->play();
    CHECK (fake->getTransportState().playing);
    fake->stop();
    fake->setPositionTicks (960);
    CHECK (fake->getTransportState().tick == 960);
    CHECK (fake->getChannelProcessor (ch.getId()) != nullptr);
    CHECK (fake->getChannelProcessor ("nope") == nullptr);
}
