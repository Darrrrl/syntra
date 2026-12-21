#include "ui/TrackpadDrums.h"

#include "engine/ProcessorRegistry.h"
#include "instruments/DrumSynth.h"
#include "ui/ChannelActions.h"
#include "ui/Theme.h"

#include <juce_gui_extra/juce_gui_extra.h>
#import <AppKit/AppKit.h>

// Keep input local to the playing surface. Touch identifies the physical corner,
// while pressure belongs to the entire click, not to an individual finger.
@interface SyntraDrumSurface : NSView
{
@public
    std::function<void (int, float, bool)> strike;
    std::function<void (int)> hover;
@private
    NSPoint contact;
    BOOL touching;
    int pending;
    float peak;
    BOOL measured;
}
@end

@implementation SyntraDrumSurface
- (instancetype)init
{
    if ((self = [super initWithFrame:NSZeroRect]))
    {
        pending = -1;
        self.allowedTouchTypes = NSTouchTypeMaskIndirect;
        self.wantsRestingTouches = YES;
        self.pressureConfiguration = [[[NSPressureConfiguration alloc] initWithPressureBehavior:NSPressureBehaviorPrimaryGeneric] autorelease];
    }
    return self;
}

- (BOOL)acceptsFirstMouse:(NSEvent*)event { return YES; }

- (void)updateTouch:(NSEvent*)event phase:(NSTouchPhase)phase
{
    NSTouch* touch = [event touchesMatchingPhase:phase inView:self].anyObject;
    touching = touch != nil;
    if (touching)
        contact = touch.normalizedPosition;
    if (hover)
        hover (touching ? syntra::trackpad::zone (contact.x, contact.y) : -1);
}

- (void)touchesBeganWithEvent:(NSEvent*)event { [self updateTouch:event phase:NSTouchPhaseBegan]; }
- (void)touchesMovedWithEvent:(NSEvent*)event { [self updateTouch:event phase:NSTouchPhaseMoved]; }
- (void)touchesEndedWithEvent:(NSEvent*)event { [self updateTouch:event phase:NSTouchPhaseTouching]; }
- (void)touchesCancelledWithEvent:(NSEvent*)event
{
    touching = NO;
    if (hover)
        hover (-1);
}

- (void)fire
{
    [NSObject cancelPreviousPerformRequestsWithTarget:self selector:@selector(fire) object:nil];
    const int pad = std::exchange (pending, -1);
    if (pad >= 0 && strike && self.window.isVisible && !self.isHiddenOrHasHiddenAncestor)
        strike (pad, peak, measured);
}

- (void)mouseDown:(NSEvent*)event
{
    if (pending >= 0)
        [self fire];
    const NSPoint local = [self convertPoint:event.locationInWindow fromView:nil];
    const NSPoint position = touching ? contact : NSMakePoint (local.x / self.bounds.size.width, local.y / self.bounds.size.height);
    pending = syntra::trackpad::zone (position.x, position.y);
    measured = NO;
    peak = 0;
    // Force Touch sends a stream after mouseDown. Collect only the attack.
    [self performSelector:@selector(fire) withObject:nil afterDelay:0.018 inModes:@[NSRunLoopCommonModes]];
}

- (void)pressureChangeWithEvent:(NSEvent*)event
{
    if (pending >= 0 && event.stage > 0)
    {
        measured = YES;
        peak = std::max (peak, event.pressure);
        if (peak >= 1.0f)
            [self fire];
    }
}

- (void)mouseUp:(NSEvent*)event { [self fire]; }
@end

namespace syntra::trackpad
{
namespace
{
    constexpr std::array<const char*, 4> names{"Hi-Hat", "Clap", "Kick", "Snare"};
    constexpr std::array<const char*, 4> presets{"Hat: Closed", "Clap: Classic", "Kick: Punchy", "Snare: Classic"};
    constexpr std::array<const char*, 4> corners{"Top left", "Top right", "Bottom left", "Bottom right"};
    constexpr std::array<juce::uint32, 4> colours{0xff5dcebf, 0xffb49af7, 0xffffac51, 0xffff837c};
    juce::Identifier noteKey (int pad) { return juce::Identifier ("trackpadNote" + juce::String (pad)); }
    juce::Identifier mappingKey (int pad) { return juce::Identifier ("trackpadChannel" + juce::String (pad)); }
}

Mapping addKit (UiContext& context)
{
    Mapping result;
    auto* undo = context.beginEdit (TRANS ("Add drum kit"));
    const auto available = DrumSynth::getPresetNames();
    for (int i = 0; i < 4; ++i)
    {
        auto channel = context.project.addChannel (names[i], makeBuiltinProcessorType (DrumSynth::kTypeId), undo);
        channel.setProcessorState (DrumSynth::createState (available.indexOf (presets[i])), undo);
        addToPattern (context.getSelectedPattern(), channel.getId(), undo);
        result[i] = channel.getId();
        context.project.getUiState().setProperty (mappingKey (i), result[i], undo);
        context.project.getUiState().setProperty (noteKey (i), kStepKey, undo);
    }
    return result;
}

namespace
{
    class Pads final : public ModelView, private juce::Timer
    {
    public:
        explicit Pads (UiContext& c) : ModelView (c)
        {
            auto* view = [[SyntraDrumSurface alloc] init];
            view->strike = [this] (int pad, float pressure, bool measured) { hit (pad, pressure, measured); };
            view->hover = [this] (int pad)
            {
                if (std::exchange (hovered, pad) != pad)
                    repaint();
            };
            surface.setView (view);
            [view release];
            addAndMakeVisible (surface);
            for (int i = 0; i < 4; ++i)
            {
                auto& note = notes[i];
                note.setSliderStyle (juce::Slider::IncDecButtons);
                note.setRange (0, 127, 1);
                note.setTextBoxStyle (juce::Slider::TextBoxLeft, false, 40, 26);
                note.setTitle (TRANS ("MIDI note"));
                note.onValueChange = [this, i]
                { context.project.getUiState().setProperty (noteKey (i), static_cast<int> (notes[i].getValue()), nullptr); };
                addAndMakeVisible (note);
                auto& box = assignments[i];
                addAndMakeVisible (box);
                box.setTextWhenNothingSelected (TRANS ("Choose channel"));
                box.onChange = [this, i]
                {
                    const int index = assignments[i].getSelectedItemIndex();
                    if (index >= 0)
                    {
                        mapping[i] = channelIds[index];
                        context.project.getUiState().setProperty (mappingKey (i), mapping[i], nullptr);
                        repaint();
                    }
                };
            }
            auto state = context.project.getUiState();
            sensitivity.setRange (0.25, 3.0, 0.05);
            sensitivity.setTextBoxStyle (juce::Slider::TextBoxRight, false, 72, 24);
            sensitivity.setTextValueSuffix ("x");
            sensitivity.setValue (state.getProperty ("trackpadSensitivity", 1.0), juce::dontSendNotification);
            sensitivity.onValueChange = [this]
            { context.project.getUiState().setProperty ("trackpadSensitivity", sensitivity.getValue(), nullptr); };
            haptics.setToggleState (state.getProperty ("trackpadHaptics", true), juce::dontSendNotification);
            haptics.onClick = [this]
            { context.project.getUiState().setProperty ("trackpadHaptics", haptics.getToggleState(), nullptr); };
            kit.onClick = [this]
            {
                addKit (context);
                modelChanged();
            };
            addAndMakeVisible (kit);
            addAndMakeVisible (haptics);
            addAndMakeVisible (sensitivity);
            modelChanged();
            setSize (806, 410);
        }

        ~Pads() override
        {
            auto* view = (SyntraDrumSurface*) surface.getView();
            [NSObject cancelPreviousPerformRequestsWithTarget:view];
            view->strike = {};
            view->hover = {};
            for (int i = 0; i < 4; ++i)
                release (i);
        }

        void resized() override
        {
            surface.setBounds (18, 54, 486, 300);
            for (int i = 0; i < 4; ++i)
            {
                assignments[i].setBounds (524, 72 + 58 * i, 166, 29);
                notes[i].setBounds (698, 72 + 58 * i, 90, 29);
            }
            kit.setBounds (524, 298, 264, 32);
            haptics.setBounds (524, 360, 264, 32);
            sensitivity.setBounds (125, 360, 379, 32);
        }

        void paint (juce::Graphics& g) override
        {
            g.fillAll (findColour (themePanel));
            g.setColour (findColour (themeText));
            g.setFont (juce::FontOptions (14.0f));
            g.drawText (TRANS ("Keep the pointer over the pads. Press a trackpad corner to play."), 19, 9, 490, 34, juce::Justification::centredLeft);
            g.drawText (TRANS ("Sensitivity"), 19, 360, 102, 32, juce::Justification::centredLeft);
            g.drawText (status, 524, 9, 264, 34, juce::Justification::centredLeft);
            for (int i = 0; i < 4; ++i)
            {
                const auto colour = juce::Colour (colours[i]);
                const auto area = juce::Rectangle<int> (18 + 246 * (i % 2), 54 + 153 * (i / 2), 240, 147);
                g.setColour (colour);
                g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
                g.drawText (juce::translate (corners[i]), 524, 50 + 58 * i, 166, 22, juce::Justification::centredLeft);
                g.setColour (findColour (themeTextDim));
                g.drawText (TRANS ("MIDI note"), 698, 50 + 58 * i, 90, 22, juce::Justification::centredLeft);
                g.setColour (colour.withAlpha (0.10f + flash[i] * 0.55f));
                g.fillRoundedRectangle (area.toFloat(), 10);
                g.setColour (colour.withAlpha (hovered == i ? 1.0f : 0.35f));
                g.drawRoundedRectangle (area.toFloat().reduced (1), 10, hovered == i ? 2.0f : 1.0f);
                g.setColour (colour);
                g.drawText (juce::translate (corners[i]), area.reduced (14).withHeight (18), juce::Justification::centredLeft);
                g.setColour (findColour (themeText));
                g.setFont (juce::FontOptions (24.0f, juce::Font::bold));
                const auto label = mapping[i].isEmpty() ? juce::String ("—") : assignments[i].getText();
                g.drawFittedText (label, area.reduced (12, 38), juce::Justification::centred, 2);
                g.setColour (colour);
                g.fillRoundedRectangle (area.toFloat().reduced (14).removeFromBottom (5).withWidth (212 * levels[i]), 2);
            }
        }

    private:
        bool showsNotes() const override { return false; }
        void modelChanged() override
        {
            const auto channels = context.project.getChannels();
            channelIds.clear();
            juce::StringArray labels;
            for (const auto& channel : channels)
            {
                channelIds.add (channel.getId());
                labels.add (channel.getName());
            }
            for (int i = 0; i < 4; ++i)
            {
                notes[i].setValue (context.project.getUiState().getProperty (noteKey (i), kStepKey), juce::dontSendNotification);
                auto& box = assignments[i];
                box.clear (juce::dontSendNotification);
                box.addItemList (labels, 1);
                const auto saved = context.project.getUiState()[mappingKey (i)].toString();
                int index = channelIds.indexOf (saved);
                if (index < 0)
                    index = labels.indexOf (names[i], true);
                mapping[i] = index >= 0 ? channelIds[index] : juce::String();
                box.setSelectedItemIndex (index, juce::dontSendNotification);
            }
            if (channelIds.isEmpty())
                status = TRANS ("Add a kit to start");
            else if (status == TRANS ("Add a kit to start"))
                status = TRANS ("Ready");
            repaint();
        }

        void hit (int pad, float pressure, bool measured)
        {
            const auto id = mapping[pad];
            if (!context.project.findChannel (id).isValid())
            {
                status = TRANS ("Choose a channel or add a kit");
                repaint();
                return;
            }
            const int key = static_cast<int> (notes[pad].getValue());
            for (int i = 0; i < 4; ++i)
                if ((held[i] == id && heldKeys[i] == key) || i == pad)
                    release (i);
            const float level = measured ? velocity (pressure, static_cast<float> (sensitivity.getValue())) : kStepVelocity;
            held[pad] = id;
            heldKeys[pad] = key;
            context.performNote (id, key, level, true);
            if (haptics.getToggleState())
                [NSHapticFeedbackManager.defaultPerformer performFeedbackPattern:NSHapticFeedbackPatternGeneric
                                                               performanceTime:NSHapticFeedbackPerformanceTimeNow];
            levels[pad] = level;
            flash[pad] = 1.0f;
            status = (measured ? TRANS ("Velocity") : TRANS ("Fixed velocity")) + "  " + juce::String (juce::roundToInt (level * 127));
            startTimerHz (60);
            repaint();
        }

        void release (int i)
        {
            if (held[i].isNotEmpty())
                context.performNote (std::exchange (held[i], {}), heldKeys[i], 0.0f, false);
        }

        void timerCallback() override
        {
            bool active = false;
            for (int i = 0; i < 4; ++i)
            {
                flash[i] = juce::jmax (0.0f, flash[i] - 0.08f);
                if (flash[i] < 0.6f)
                    release (i);
                active |= flash[i] > 0;
            }
            repaint();
            if (!active)
                stopTimer();
        }

        juce::NSViewComponent surface;
        std::array<juce::ComboBox, 4> assignments;
        std::array<juce::Slider, 4> notes;
        std::array<int, 4> heldKeys{};
        juce::StringArray channelIds;
        Mapping mapping, held;
        std::array<float, 4> flash{}, levels{};
        int hovered = -1;
        juce::String status{TRANS ("Ready")};
        juce::TextButton kit{TRANS ("Add drum kit")};
        juce::ToggleButton haptics{TRANS ("Haptic feedback")};
        juce::Slider sensitivity;
    };

    class DrumWindow final : public juce::DocumentWindow
    {
    public:
        DrumWindow (UiContext& c, juce::Component& owner)
            : DocumentWindow (TRANS ("Trackpad drums"), owner.findColour (themePanel), closeButton)
        {
            setUsingNativeTitleBar (true);
            setContentOwned (new Pads (c), true);
            centreAroundComponent (&owner, getWidth(), getHeight());
        }
        void closeButtonPressed() override { setVisible (false); }
    };
}

std::unique_ptr<juce::DocumentWindow> createWindow (UiContext& context, juce::Component& owner)
{
    return std::make_unique<DrumWindow> (context, owner);
}
} // namespace syntra::trackpad
