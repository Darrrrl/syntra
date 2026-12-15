#include "ui/InstrumentPanel.h"

#include "instruments/Sampler.h"
#include "instruments/Synth.h"
#include "ui/PluginLibrary.h"
#include "ui/ProcessorEdit.h"

namespace syntra
{
namespace
{
    constexpr int kHeaderHeight = 34;
    constexpr int kKeyboardHeight = 54;
    constexpr int kSectionGap = 5;
    constexpr int kRefreshRate = 24;
    constexpr int kPluginTextHeight = 36;
    constexpr int kOpenButtonWidth = 220;
    constexpr int kOpenButtonHeight = 34;

    std::vector<ControlSpec> createOscillatorSpecs (bool first)
    {
        return {{first ? "osc1_wave" : "osc2_wave", "Wave", "The basic character: saw is bright, square hollow, triangle soft, sine pure"},
                {first ? "osc1_level" : "osc2_level", "Level", "How loud this oscillator is"},
                {first ? "osc1_semi" : "osc2_semi", "Pitch", "Moves the pitch in semitones, 12 is one octave"},
                {first ? "osc1_fine" : "osc2_fine", "Fine", "Detunes slightly. Two oscillators a little apart sound fatter"},
                {first ? "osc1_width" : "osc2_width", "Width", "Only for the square wave: away from 50% sounds thinner and more nasal"}};
    }

    const std::vector<SectionSpec>& getSynthSections()
    {
        static const std::vector<SectionSpec> sections{
            {"Oscillator 1", createOscillatorSpecs (true)},
            {"Oscillator 2", createOscillatorSpecs (false)},
            {"Sub and noise",
             {{"sub_level", "Sub", "Adds a deep sine one octave below. Good for basses"},
              {"noise_level", "Noise", "Adds hiss, for wind, breath and sweeps"}}},
            {"Unison",
             {{"unison_voices", "Voices", "Plays several copies of the sound at once"},
              {"unison_detune", "Detune", "How far the copies are out of tune. More sounds wider and fatter"},
              {"unison_spread", "Spread", "Spreads the copies between left and right"}}},
            {"Filter",
             {{"filter_type", "Type", "Which part stays: low pass keeps the lows, high pass keeps the highs"},
              {"filter_cutoff", "Cutoff", "Where the filter starts. With low pass, lower sounds darker, higher sounds brighter"},
              {"filter_resonance", "Resonance", "Emphasises the sound around the cutoff, for a whistling or squelchy tone"},
              {"filter_env", "Envelope", "How strongly the filter envelope moves the cutoff on every note"},
              {"filter_key", "Key track", "Makes higher notes brighter"},
              {"filter_drive", "Drive", "Adds warm distortion"}}},
            {"Volume envelope",
             {{"amp_attack", "Attack", "How long a note takes to fade in"},
              {"amp_decay", "Decay", "How long it takes to fall to the sustain level"},
              {"amp_sustain", "Sustain", "How loud the note stays while you hold it"},
              {"amp_release", "Release", "How long the note rings after you let go"}},
             true},
            {"Filter envelope",
             {{"filter_attack", "Attack", "How long the filter takes to open"},
              {"filter_decay", "Decay", "How long it takes to fall to the sustain level"},
              {"filter_sustain", "Sustain", "How far the filter stays open while you hold the note"},
              {"filter_release", "Release", "How long the filter takes to close after you let go"}},
             true},
            {"LFO",
             {{"lfo_wave", "Wave", "The shape of the slow movement"},
              {"lfo_rate", "Rate", "How fast it moves"},
              {"lfo_pitch", "Pitch", "Moves the pitch up and down (vibrato)"},
              {"lfo_filter", "Filter", "Moves the filter up and down (wobble)"},
              {"lfo_volume", "Volume", "Moves the volume up and down (tremolo)"}}},
            {"Playing",
             {{"voice_mode", "Mode", "Poly plays chords, mono one note at a time, legato connects notes smoothly"},
              {"glide", "Glide", "Slides from one note to the next"},
              {"velocity", "Velocity", "How much the note velocity changes the volume"},
              {"gain", "Gain", "Overall loudness of this instrument"}}}};
        return sections;
    }

    const std::vector<SectionSpec>& getSamplerSections()
    {
        static const std::vector<SectionSpec> sections{{"Sound",
                                                        {{"gain", "Gain", "Overall loudness of this instrument"},
                                                         {"pitch", "Pitch", "Moves the pitch in semitones, 12 is one octave"},
                                                         {"start", "Start", "Skips the beginning of the sound"},
                                                         {"end", "End", "Cuts off the end of the sound"}}},
                                                       {"Playing",
                                                        {{"oneshot", "One shot", "Always plays the whole sound, however short the note is"},
                                                         {"loop", "Loop", "Repeats the sound while you hold the note"},
                                                         {"reverse", "Reverse", "Plays the sound backwards"}}},
                                                       {"Volume envelope",
                                                        {{"attack", "Attack", "How long a note takes to fade in"},
                                                         {"decay", "Decay", "How long it takes to fall to the sustain level"},
                                                         {"sustain", "Sustain", "How loud the note stays while you hold it"},
                                                         {"release", "Release", "How long the note rings after you let go"}},
                                                        true}};
        return sections;
    }

} // namespace

InstrumentPanel::InstrumentPanel (UiContext& c)
    : ModelView (c)
    , controls (c, *this)
    , previousPreset (Icon::Previous, TRANS ("Previous preset"))
    , nextPreset (Icon::Next, TRANS ("Next preset"))
    , keyboard (keyboardState, juce::MidiKeyboardComponent::horizontalKeyboard)
{
    viewport.setViewedComponent (&controls, false);
    viewport.setScrollBarsShown (true, false);
    viewport.setWantsKeyboardFocus (false);
    presetBox.setWantsKeyboardFocus (false);
    presetBox.setTooltip (TRANS ("Ready-made sounds. Pick one and change it to your taste"));
    presetBox.addItemList (Synth::getPresetNames(), 1);
    presetBox.onChange = [this] { loadPreset (presetBox.getSelectedItemIndex()); };
    previousPreset.onClick = [this] { stepPreset (-1); };
    nextPreset.onClick = [this] { stepPreset (1); };
    openButton.setButtonText (TRANS ("Open the plugin window"));
    openButton.setWantsKeyboardFocus (false);
    openButton.onClick = [this] { juce::NullCheckedInvocation::invoke (context.openInstrument, channelId); };
    addChildComponent (openButton);
    keyboard.setWantsKeyboardFocus (false);
    keyboard.clearKeyMappings();
    keyboard.setAvailableRange (24, 108);
    keyboard.setLowestVisibleKey (36);
    keyboard.setOctaveForMiddleC (4);
    keyboard.setScrollButtonsVisible (false);
    keyboardState.addListener (this);
    context.addNoteListener (this);

    for (juce::Component* child : std::initializer_list<juce::Component*>{&viewport, &presetBox, &previousPreset, &nextPreset, &keyboard})
    {
        addAndMakeVisible (child);
    }

    cursor.onMoved = [this] (const KeyTarget& target)
    {
        if (controls.isParentOf (target.component))
        {
            scrollIntoView (viewport, controls.getLocalArea (target.component, target.component->getLocalBounds()));
        }
    };

    lookAndFeelChanged();
    modelChanged();
    startTimerHz (kRefreshRate);
}

InstrumentPanel::~InstrumentPanel()
{
    context.removeNoteListener (this);
    keyboardState.removeListener (this);
    stopTimer();
}

BuiltinProcessor* InstrumentPanel::getProcessor() const
{
    BuiltinProcessor* processor = dynamic_cast<BuiltinProcessor*> (context.engine.getChannelProcessor (channelId));
    return processor != nullptr && processor->getTypeId() == typeId ? processor : nullptr;
}

void InstrumentPanel::lookAndFeelChanged()
{
    keyboard.setColour (juce::MidiKeyboardComponent::whiteNoteColourId, juce::Colour (0xffd8dde2));
    keyboard.setColour (juce::MidiKeyboardComponent::blackNoteColourId, juce::Colour (0xff22272c));
    keyboard.setColour (juce::MidiKeyboardComponent::keySeparatorLineColourId, juce::Colour (0xff8b949c));
    keyboard.setColour (juce::MidiKeyboardComponent::keyDownOverlayColourId, findColour (themeAccent).withAlpha (0.7f));
    keyboard.setColour (juce::MidiKeyboardComponent::mouseOverKeyOverlayColourId, findColour (themeAccent).withAlpha (0.25f));
    keyboard.setColour (juce::MidiKeyboardComponent::shadowColourId, juce::Colours::transparentBlack);
}

void InstrumentPanel::modelChanged()
{
    const Channel channel = context.getSelectedChannel();
    const juce::String newChannel = channel.isValid() ? channel.getId() : juce::String();
    const juce::String fullType = channel.isValid() ? channel.getProcessorType() : juce::String();
    const juce::String newType = isPluginType (fullType) ? fullType : builtinTypeIdFrom (fullType);
    if (newChannel != channelId || newType != typeId)
    {
        keyboardState.allNotesOff (0);
        channelId = newChannel;
        typeId = newType;
        showHeldNotes();
        rebuild();
    }
    repaint();
}

void InstrumentPanel::timerCallback()
{
    if (!isShowing())
        return;
    if (controls.isEmpty() && getProcessor() != nullptr)
    {
        rebuild();
    }

    refresh();
}

void InstrumentPanel::rebuild()
{
    controls.clear();
    openButton.setVisible (showsPlugin());
    const bool isSynth = typeId == Synth::kTypeId;
    for (juce::Component* child : std::initializer_list<juce::Component*>{&presetBox, &previousPreset, &nextPreset})
    {
        child->setVisible (isSynth);
    }

    BuiltinProcessor* processor = getProcessor();
    if (processor == nullptr)
        return;

    std::vector<SectionSpec> specs = isSynth ? getSynthSections() : std::vector<SectionSpec>();
    if (typeId == Sampler::kTypeId)
    {
        specs = getSamplerSections();
    }
    if (specs.empty())
    {
        specs = createGenericSections (*processor);
    }

    controls.build (*processor, specs);
    layoutSections();
    refresh();
}

void InstrumentPanel::refresh()
{
    BuiltinProcessor* processor = getProcessor();
    if (processor == nullptr)
        return;

    controls.refresh();

    const Synth* synth = dynamic_cast<const Synth*> (processor);
    if (synth != nullptr)
    {
        presetBox.setSelectedItemIndex (Synth::getPresetNames().indexOf (synth->getPresetName()), juce::dontSendNotification);
    }
}

void InstrumentPanel::loadPreset (int index)
{
    Synth* synth = dynamic_cast<Synth*> (getProcessor());
    if (synth == nullptr || index < 0)
        return;

    beginChange (TRANS ("Load preset"), false);
    synth->applyPreset (index);
    commitChange();
    refresh();
}

void InstrumentPanel::stepPreset (int offset)
{
    const int count = presetBox.getNumItems();
    loadPreset ((juce::jmax (0, presetBox.getSelectedItemIndex()) + offset + count) % count);
}

void InstrumentPanel::beginChange (const juce::String& editName, bool continuesEdit)
{
    BuiltinProcessor* processor = getProcessor();
    stateBefore = processor != nullptr ? encodeProcessorState (*processor) : juce::String();
    if (!continuesEdit)
    {
        context.beginEdit (editName);
    }
}

void InstrumentPanel::commitChange()
{
    BuiltinProcessor* processor = getProcessor();
    const juce::String before = std::exchange (stateBefore, {});
    if (processor != nullptr && before.isNotEmpty())
    {
        changeProcessorState (context, channelId, before, encodeProcessorState (*processor), context.continueEdit());
    }
}

bool InstrumentPanel::showsPlugin() const { return isPluginType (typeId); }

void InstrumentPanel::paintPlugin (juce::Graphics& g, const Channel& channel)
{
    const bool isMissing = context.engine.getChannelProcessor (channel.getId()) == nullptr;
    const juce::Rectangle<int> area = openButton.getBounds().translated (0, -kPluginTextHeight - 8).withHeight (kPluginTextHeight);
    g.setColour (findColour (isMissing ? themeWarning : themeTextDim));
    g.setFont (juce::FontOptions (13.0f));
    g.drawFittedText (isMissing ? TRANS ("Plugin not found. Its settings stay in the song.") : TRANS ("This plugin has its own window."),
                      area.withSizeKeepingCentre (getWidth() - 20, kPluginTextHeight), juce::Justification::centredBottom, 2);
}

std::vector<KeyTarget> InstrumentPanel::getKeyTargets()
{
    std::vector<KeyTarget> targets;
    if (openButton.isVisible())
    {
        targets.push_back (makeKeyTarget (*this, openButton));
    }
    if (presetBox.isVisible())
    {
        targets.push_back (makeKeyTarget (*this, presetBox));
        targets.push_back (makeKeyTarget (*this, previousPreset));
        targets.push_back (makeKeyTarget (*this, nextPreset));
    }
    controls.addKeyTargets (*this, targets);

    return targets;
}

bool InstrumentPanel::isKeyShown (int key) const { return keyboardState.isNoteOnForChannels (0xffff, key); }

void InstrumentPanel::handleNoteOn (juce::MidiKeyboardState*, int, int key, float velocity)
{
    if (mirroring)
        return;

    playingChannel = channelId;
    playingKeys.insert (key);
    context.performNote (playingChannel, key, juce::jmax (0.3f, velocity), true);
}

void InstrumentPanel::handleNoteOff (juce::MidiKeyboardState*, int, int key, float)
{
    if (playingKeys.erase (key) > 0)
    {
        context.performNote (playingChannel, key, 0.0f, false);
    }
}

void InstrumentPanel::noteChanged (const juce::String& noteChannel, int key, bool isDown)
{
    if (noteChannel != channelId || playingKeys.count (key) > 0)
        return;

    const juce::ScopedValueSetter<bool> scope (mirroring, true);
    if (isDown)
    {
        keyboardState.noteOn (1, key, 1.0f);
    }
    else
    {
        keyboardState.noteOff (1, key, 0.0f);
    }
}

void InstrumentPanel::showHeldNotes()
{
    for (int key = 0; key < 128; ++key)
    {
        if (context.isNoteDown (channelId, key))
        {
            noteChanged (channelId, key, true);
        }
    }
}

void InstrumentPanel::paint (juce::Graphics& g)
{
    g.fillAll (findColour (themePanel));
    const Channel channel = context.project.findChannel (channelId);
    juce::Rectangle<int> header = getLocalBounds().removeFromTop (kHeaderHeight).reduced (10, 0);
    if (!channel.isValid())
    {
        drawEmptyHint (g, getLocalBounds(), TRANS ("Select a channel to see its instrument"), findColour (themeTextDim));
        return;
    }

    if (showsPlugin())
    {
        paintPlugin (g, channel);
    }
    g.setColour (channel.getColourValue());
    g.fillRoundedRectangle (header.removeFromLeft (4).withSizeKeepingCentre (4, 16).toFloat(), 2.0f);
    header.removeFromLeft (8);
    const juce::Font font (juce::FontOptions (14.0f, juce::Font::bold));
    const int nameWidth = juce::jmin (header.getWidth() / 3, juce::GlyphArrangement::getStringWidthInt (font, channel.getName()) + 10);
    g.setFont (font);
    g.setColour (findColour (themeText));
    g.drawText (channel.getName(), header.removeFromLeft (nameWidth), juce::Justification::centredLeft);
    g.setFont (juce::FontOptions (12.0f));
    g.setColour (findColour (themeTextDim));
    const int right = presetBox.isVisible() ? previousPreset.getX() - 6 : header.getRight();
    g.drawText (getProcessorName (channel.getProcessorType()), header.withRight (juce::jmax (header.getX(), right)),
                juce::Justification::centredLeft);
}

void InstrumentPanel::resized()
{
    juce::Rectangle<int> area = getLocalBounds();
    juce::Rectangle<int> header = area.removeFromTop (kHeaderHeight).reduced (8, 4);
    nextPreset.setBounds (header.removeFromRight (24));
    header.removeFromRight (3);
    presetBox.setBounds (header.removeFromRight (juce::jmin (170, header.getWidth() / 2)));
    header.removeFromRight (3);
    previousPreset.setBounds (header.removeFromRight (24));

    keyboard.setVisible (area.getHeight() > kKeyboardHeight * 3);
    if (keyboard.isVisible())
    {
        keyboard.setBounds (area.removeFromBottom (kKeyboardHeight));
        keyboard.setKeyWidth (juce::jmax (14.0f, static_cast<float> (getWidth()) / 50.0f));
    }
    viewport.setBounds (area.reduced (kSectionGap, 0));
    openButton.setBounds (area.withSizeKeepingCentre (kOpenButtonWidth, kOpenButtonHeight).translated (0, kPluginTextHeight / 2));
    layoutSections();
}

void InstrumentPanel::layoutSections() { controls.arrange (viewport.getWidth() - viewport.getScrollBarThickness()); }
} // namespace syntra
