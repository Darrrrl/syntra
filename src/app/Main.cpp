// SYNTRA application entry point. Session B owns src/app; this is Session A's M0 version.

#include "engine/EngineFacade.h"
#include "engine/ProcessorRegistry.h"
#include "engine/TestToneInstrument.h"
#include "model/Model.h"
#include "ui/MainComponent.h"

#include <juce_gui_basics/juce_gui_basics.h>

namespace syntra
{
class MainWindow final : public juce::DocumentWindow
{
public:
    MainWindow (juce::String name, std::unique_ptr<juce::Component> content)
        : DocumentWindow (std::move (name), juce::Colour (0xff2b3035), DocumentWindow::allButtons)
    {
        setUsingNativeTitleBar (true);
        setContentOwned (content.release(), true);
        setResizable (true, true);
        centreWithSize (getWidth(), getHeight());
        setVisible (true);
    }

    void closeButtonPressed() override { juce::JUCEApplication::getInstance()->systemRequestedQuit(); }
};

class SyntraApplication final : public juce::JUCEApplication
{
public:
    const juce::String getApplicationName() override { return "SYNTRA"; }
    const juce::String getApplicationVersion() override { return SYNTRA_VERSION; }
    bool moreThanOneInstanceAllowed() override { return true; }

    void initialise (const juce::String&) override
    {
        registerCoreBuiltins();

        project = Project::createDefault();
        auto channel = project->addChannel ("Test Tone", makeBuiltinProcessorType (TestToneInstrument::kTypeId), nullptr);
        engine = createEngine (project->getState(), project->getUndoManager());

        mainWindow = std::make_unique<MainWindow> ("SYNTRA", std::make_unique<MainComponent> (*engine, *project, channel.getId()));
    }

    void shutdown() override
    {
        mainWindow = nullptr;
        engine = nullptr;
        project = nullptr;
    }

    void systemRequestedQuit() override { quit(); }

private:
    std::unique_ptr<Project> project;
    std::unique_ptr<EngineFacade> engine;
    std::unique_ptr<MainWindow> mainWindow;
};
} // namespace syntra

START_JUCE_APPLICATION (syntra::SyntraApplication)
