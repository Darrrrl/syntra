#pragma once

#include "ui/Controls.h"
#include "ui/Icons.h"
#include "ui/NoteLane.h"

namespace syntra
{
class PianoRollCanvas;

/** What a left click in the piano roll does. */
enum class EditTool
{
    Draw,
    Paint,
    Erase,
    Slice,
    Select
};

class NoteToolWindow;

class PianoRoll final : public ModelView
{
public:
    explicit PianoRoll (UiContext& context);
    ~PianoRoll() override;

    bool arrowPressed (juce::Point<int> direction, const juce::ModifierKeys& mods) override;
    bool runCommand (EditCommand command) override;
    bool enterPressed() override;
    bool escapePressed() override;
    void hideKeyCursor() override;
    bool shortcutPressed (const juce::KeyPress& key) override;
    /** Runs an entry of the Tools menu (1 = quick quantize ... 8 = move into the scale, 9 = strum, 10 = arpeggiate). */
    bool runTool (int tool);
    NoteToolWindow* getToolWindow() const;
    /** Chooses the chord stamp (-1 = none, otherwise a notetools::Chord). */
    void setChord (int chord);
    void setLane (NoteLane lane);
    void setEditTool (EditTool tool);
    EditTool getEditTool() const;
    void toggleSlideMode();

    void paint (juce::Graphics& g) override;
    void resized() override;

private:
    void modelChanged() override;
    std::vector<Channel> getListedChannels() const;
    void showEditTool (EditTool tool);
    void showEditTools();

    juce::ComboBox channelBox;
    juce::ComboBox snapBox;
    juce::ComboBox scaleBox;
    juce::ComboBox rootBox;
    juce::ComboBox chordBox;
    IconButton slideButton;
    IconButton editToolButton{Icon::Pencil, {}};
    juce::TextButton toolsButton{TRANS ("Tools")};
    std::unique_ptr<PianoRollCanvas> canvas;
};
} // namespace syntra
