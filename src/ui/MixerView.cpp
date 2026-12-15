#include "ui/MixerView.h"

#include "engine/ProcessorRegistry.h"
#include "ui/Assets.h"
#include "ui/AudioInputs.h"
#include "ui/AutomationTargets.h"
#include "ui/DeletionEffect.h"
#include "ui/PluginLibrary.h"

namespace syntra
{
namespace
{
    constexpr int kStripWidth = 62;
    constexpr int kMasterWidth = 76;
    constexpr int kSlotRackWidth = 190;
    constexpr int kSlotHeight = 26;
    constexpr int kSmallestSlotHeight = 18;
    constexpr int kRackTitleHeight = 30;
    constexpr int kRackOutputHeight = 24;
    constexpr int kBypassWidth = 24;
} // namespace

class MixerStrip final : public juce::Component, public juce::DragAndDropTarget
{
public:
    MixerStrip (UiContext& c, int insertIndex)
        : context (c)
        , index (insertIndex)
        , pan (c, TRANS ("Insert panning"), {-1.0, 1.0}, 0.0)
        , fader (c, TRANS ("Insert volume"), juce::Slider::LinearVertical, {0.0, 1.0}, 0.8)
        , meter (c, insertIndex)
        , mute (TRANS ("Insert on or off (Ctrl+click: solo)"), themeMeter)
        , solo (TRANS ("Solo"), themeAccent)
        , arm (TRANS ("Arm for recording"), themeWarning)
    {
        pan.textFromValueFunction = formatPan;
        pan.onEdit = [this] (float value, juce::UndoManager* undo) { getInsert().setPan (value, undo); };
        fader.textFromValueFunction = formatFader;
        fader.setPopupDisplayEnabled (true, false, nullptr);
        fader.onEdit = [this] (float value, juce::UndoManager* undo) { getInsert().setVolume (value, undo); };
        attachTarget (context, pan, [this] { return createInsertTarget (index, "pan"); });
        attachTarget (context, fader, [this] { return createInsertTarget (index, "volume"); });
        mute.onPress = [this] (bool exclusive)
        {
            if (exclusive)
            {
                context.toggleInsertSolo (index);
                return;
            }

            getInsert().setMuted (!getInsert().isMuted(), context.beginEdit (TRANS ("Mute insert")));
        };
        solo.onClick = [this] { getInsert().setSolo (!getInsert().isSolo(), context.beginEdit (TRANS ("Solo insert"))); };
        arm.onClick = [this] { toggleInsertArmed (context, index); };
        ToggleSweep::add (
            mute, "mute", [this] { return getInsert().isMuted(); },
            [this] { getInsert().setMuted (!getInsert().isMuted(), context.continueEdit()); });
        ToggleSweep::add (
            solo, "solo", [this] { return getInsert().isSolo(); },
            [this] { getInsert().setSolo (!getInsert().isSolo(), context.continueEdit()); });
        ToggleSweep::add (
            arm, "arm", [this] { return getInsert().isArmed(); },
            [this] { getInsert().setArmed (!getInsert().isArmed(), context.continueEdit()); });
        for (juce::Component* child : std::initializer_list<juce::Component*>{&pan, &fader, &meter, &mute, &solo, &arm})
        {
            addAndMakeVisible (child);
        }
        addChildComponent (nameEditor);
        addMouseListener (&selector, true);
    }

    bool isInterestedInDragSource (const SourceDetails& details) override
    {
        const std::optional<Asset> asset = Asset::fromDescription (details.description);
        return asset.has_value() && asset->kind == Asset::Kind::Effect;
    }

    void itemDropped (const SourceDetails& details) override
    {
        const std::optional<Asset> asset = Asset::fromDescription (details.description);
        if (asset.has_value())
        {
            context.selectInsert (index);
            const int slot = addAssetEffect (getInsert(), -1, *asset, context.beginEdit (TRANS ("Add effect")));
            if (slot >= 0)
            {
                juce::NullCheckedInvocation::invoke (context.openEffect, index, slot);
            }
        }
    }

    int getIndex() const { return index; }

    void stepVolume (float steps, const juce::ModifierKeys& mods) { fader.stepValue (steps, mods); }

    void addKeyTargets (juce::Component& owner, std::vector<KeyTarget>& targets)
    {
        for (ParameterSlider* slider : std::initializer_list<ParameterSlider*>{&fader, &pan})
        {
            targets.push_back (makeKeyTarget (owner, *slider));
        }
        for (juce::Button* button : std::initializer_list<juce::Button*>{&mute, &solo, &arm})
        {
            targets.push_back (makeKeyTarget (owner, *button));
        }
    }

    void rename()
    {
        nameEditor.open (getLocalBounds().withHeight (30).withTrimmedTop (8).reduced (2, 0), getInsert().getName(),
                         [this] (const juce::String& name) { getInsert().setName (name, context.beginEdit (TRANS ("Rename insert"))); });
    }

    void refreshValues()
    {
        const MixerInsert insert = getInsert();
        showAutomatedValue (context, pan, createInsertTarget (index, "pan"), insert.getPan());
        showAutomatedValue (context, fader, createInsertTarget (index, "volume"), insert.getVolume());
        const float volume = static_cast<float> (fader.getValue());
        if (!juce::exactlyEqual (std::exchange (shownVolume, volume), volume))
        {
            repaint (valueArea);
        }
    }

    void refresh()
    {
        const MixerInsert insert = getInsert();
        refreshValues();
        mute.setToggleState (!insert.isMuted(), juce::dontSendNotification);
        solo.setToggleState (insert.isSolo(), juce::dontSendNotification);
        arm.setToggleState (insert.isArmed(), juce::dontSendNotification);
        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        const MixerInsert insert = getInsert();
        const bool selected = context.getSelectedInsert() == index;
        const juce::Rectangle<float> area = getLocalBounds().toFloat().reduced (1.0f, 0.0f);
        const juce::Colour base = findColour (selected ? themeControl : (index == 0 ? themePanelHeader : themePanel));
        g.setGradientFill (juce::ColourGradient::vertical (base.brighter (0.05f), 0.0f, base.darker (0.12f), area.getBottom()));
        g.fillRoundedRectangle (area, 4.0f);
        g.setColour (findColour (selected ? themeAccent : themeGrid));
        g.drawRoundedRectangle (area.reduced (0.5f), 4.0f, 1.0f);

        const juce::Rectangle<float> label = area.withHeight (34.0f).reduced (4.0f, 4.0f);
        g.setColour (insert.getColourValue().withAlpha (0.9f));
        g.fillRoundedRectangle (label.withHeight (3.0f), 1.5f);
        g.setColour (findColour (insert.isMuted() ? themeTextDim : themeText));
        g.setFont (juce::FontOptions (11.0f, selected ? juce::Font::bold : juce::Font::plain));
        g.drawFittedText (insert.getName(), label.withTrimmedTop (4.0f).toNearestInt(), juce::Justification::centred, 1, 0.75f);

        g.setColour (findColour (themeTextDim));
        g.setFont (juce::FontOptions (10.5f));
        g.drawText (formatFader (fader.getValue()).upToFirstOccurrenceOf (" ", false, false), valueArea, juce::Justification::centred);
        g.setFont (juce::FontOptions (10.5f, juce::Font::bold));
        g.drawText (index == 0 ? juce::String ("M") : juce::String (index), numberArea, juce::Justification::centred);
    }

    void resized() override
    {
        juce::Rectangle<int> area = getLocalBounds().reduced (4, 0);
        area.removeFromTop (34);
        area.removeFromBottom (4);
        numberArea = area.removeFromBottom (16);
        juce::Rectangle<int> buttons = area.removeFromBottom (20);
        const int buttonWidth = buttons.getWidth() / 3;
        mute.setBounds (buttons.removeFromLeft (buttonWidth));
        solo.setBounds (buttons.removeFromLeft (buttonWidth));
        arm.setBounds (buttons);
        pan.setBounds (area.removeFromTop (32).withSizeKeepingCentre (30, 30));
        valueArea = area.removeFromBottom (16);
        area.removeFromTop (2);
        meter.setBounds (area.removeFromLeft (14).reduced (1, 4));
        fader.setBounds (area.reduced (2, 0));
    }

private:
    struct Selector final : public juce::MouseListener
    {
        explicit Selector (MixerStrip& s) : strip (s) {}

        void mouseDown (const juce::MouseEvent&) override { strip.context.selectInsert (strip.index); }

        MixerStrip& strip;
    };

    MixerInsert getInsert() const { return context.project.getInsert (index); }

    UiContext& context;
    int index;
    Knob pan;
    ParameterSlider fader;
    LevelMeter meter;
    LedButton mute;
    LedButton solo;
    LedButton arm;
    NameEditor nameEditor;
    Selector selector{*this};
    juce::Rectangle<int> valueArea;
    float shownVolume = -1.0f;
    juce::Rectangle<int> numberArea;
};

class SlotRack final : public juce::Component, public juce::DragAndDropTarget
{
public:
    explicit SlotRack (UiContext& c) : context (c) {}

    void paint (juce::Graphics& g) override
    {
        const MixerInsert insert = getInsert();
        g.setColour (findColour (themeText));
        g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
        g.drawText (insert.getName(), 8, 0, getWidth() - 12, kRackTitleHeight, juce::Justification::centredLeft);

        for (int i = 0; i < MixerInsert::kNumSlots; ++i)
        {
            paintSlot (g, i, insert.isValid() ? insert.getSlot (i) : Slot());
        }

        const int y = getSlotBounds (MixerInsert::kNumSlots).getY() + 2;
        const int target = getRouteTarget (insert);
        g.setColour (findColour (themeTextDim));
        g.setFont (juce::FontOptions (12.0f));
        const juce::String text =
            target < 0 ? TRANS ("Output: audio device") : TRANS ("Output") + ": " + context.project.getInsert (target).getName();
        g.drawText (text, 8, y, getWidth() - 12, 20, juce::Justification::centredLeft);
        if (hasInput())
        {
            paintInput (g, insert);
        }
        else
        {
            g.drawText (TRANS ("Input") + ": " + TRANS ("all mixer tracks"), getInputBounds().translated (4, 0),
                        juce::Justification::centredLeft);
        }
        deletions.paint (g);
    }

    void addKeyTargets (juce::Component& owner, std::vector<KeyTarget>& targets)
    {
        for (int i = 0; i < MixerInsert::kNumSlots; ++i)
        {
            const juce::Rectangle<int> row = owner.getLocalArea (this, getSlotBounds (i).reduced (0, 2));
            const bool used = getInsert().isValid() && getInsert().getSlot (i).isValid();
            targets.push_back ({this, used ? row.withTrimmedRight (kBypassWidth) : row, [this, i] { open (i); }, {}, {}});
            if (used)
            {
                targets.back().remove = [this, i] { removeEffect (i); };
                targets.push_back ({this, row.withLeft (row.getRight() - kBypassWidth), [this, i] { toggleBypass (i); }, {}, {}});
            }
        }
        if (hasInput())
        {
            targets.push_back ({this, owner.getLocalArea (this, getInputBounds()), [this] { openInputMenu(); }, {}, {}});
        }
    }

    void mouseMove (const juce::MouseEvent& event) override { setHovered (getSlotAt (event.getPosition())); }

    void mouseExit (const juce::MouseEvent&) override { setHovered (-1); }

    bool isInterestedInDragSource (const SourceDetails& details) override
    {
        const std::optional<Asset> asset = Asset::fromDescription (details.description);
        return asset.has_value() && asset->kind == Asset::Kind::Effect;
    }

    void itemDragMove (const SourceDetails& details) override { setHovered (getSlotAt (details.localPosition)); }
    void itemDragExit (const SourceDetails&) override { setHovered (-1); }

    void itemDropped (const SourceDetails& details) override
    {
        const std::optional<Asset> asset = Asset::fromDescription (details.description);
        setHovered (-1);
        if (asset.has_value())
        {
            const int slot =
                addAssetEffect (getInsert(), getSlotAt (details.localPosition), *asset, context.beginEdit (TRANS ("Add effect")));
            if (slot >= 0)
            {
                open (slot);
            }
        }
    }

    void mouseDown (const juce::MouseEvent& event) override
    {
        if (hasInput() && !event.mods.isMiddleButtonDown() && getInputBounds().contains (event.getPosition()))
        {
            openInputMenu();
            return;
        }

        const int index = getSlotAt (event.getPosition());
        if (index < 0 || event.mods.isMiddleButtonDown())
            return;

        const Slot slot = getInsert().getSlot (index);
        if (slot.isValid() && event.x > getWidth() - kBypassWidth - 4)
        {
            toggleBypass (index);
            bypasses = slot.isBypassed();
            return;
        }

        if (event.mods.isPopupMenu())
        {
            showMenu (index);
            return;
        }

        open (index);
    }

    void mouseDrag (const juce::MouseEvent& event) override
    {
        if (!bypasses.has_value())
            return;

        for (int i = 0; i < MixerInsert::kNumSlots; ++i)
        {
            Slot slot = getInsert().getSlot (i);
            const juce::Rectangle<int> row = getSlotBounds (i);
            if (slot.isValid() && event.y >= row.getY() && event.y < row.getBottom() && slot.isBypassed() != *bypasses)
            {
                slot.setBypassed (*bypasses, context.continueEdit());
            }
        }
    }

    void mouseUp (const juce::MouseEvent&) override { bypasses.reset(); }

private:
    MixerInsert getInsert() const { return context.project.getInsert (context.getSelectedInsert()); }

    bool hasInput() const { return getInsert().isValid() && getInsert().getIndex() != 0; }

    juce::Rectangle<int> getInputBounds() const
    {
        return juce::Rectangle<int> (4, kRackTitleHeight - 2, getWidth() - 8, kSlotHeight).reduced (0, 1);
    }

    void openInputMenu() { showInputMenu (context, context.getSelectedInsert(), *this, getInputBounds()); }

    void paintInput (juce::Graphics& g, const MixerInsert& insert) const
    {
        const juce::Rectangle<float> area = getInputBounds().toFloat();
        g.setColour (findColour (themeControl));
        g.fillRoundedRectangle (area, 3.0f);
        g.setColour (findColour (insert.isArmed() ? themeWarning : themeBackground));
        g.fillEllipse (juce::Rectangle<float> (8.0f, 8.0f).withCentre ({area.getX() + 11.0f, area.getCentreY()}));
        g.setColour (findColour (themeText));
        g.setFont (juce::FontOptions (12.0f));
        g.drawText (TRANS ("Input") + ": " + describeInput (insert.getInputDevice()), area.withTrimmedLeft (24.0f).withTrimmedRight (20.0f),
                    juce::Justification::centredLeft);
        juce::Path arrow;
        const juce::Point<float> tip (area.getRight() - 12.0f, area.getCentreY() + 2.5f);
        arrow.addTriangle (tip.translated (-4.0f, -5.0f), tip.translated (4.0f, -5.0f), tip);
        g.fillPath (arrow);
    }

    void toggleBypass (int index)
    {
        Slot slot = getInsert().getSlot (index);
        slot.setBypassed (!slot.isBypassed(), context.beginEdit (TRANS ("Bypass effect")));
    }

    static int getRouteTarget (const MixerInsert& insert)
    {
        if (!insert.isValid() || insert.getIndex() == 0)
            return -1;

        for (const Route& route : insert.getRoutes())
        {
            if (!route.isSidechain())
                return route.getTargetInsert();
        }

        return 0;
    }

    juce::Rectangle<int> getSlotBounds (int index) const
    {
        return {4, kRackTitleHeight + kSlotHeight + index * getSlotHeight(), getWidth() - 8, getSlotHeight()};
    }

    int getSlotHeight() const
    {
        const int available = getHeight() - kRackTitleHeight - kSlotHeight - kRackOutputHeight;
        return juce::jlimit (kSmallestSlotHeight, kSlotHeight, available / MixerInsert::kNumSlots);
    }

    int getSlotAt (juce::Point<int> position) const
    {
        for (int i = 0; i < MixerInsert::kNumSlots; ++i)
        {
            if (getSlotBounds (i).contains (position))
                return i;
        }

        return -1;
    }

    void setHovered (int index)
    {
        if (hovered == index)
            return;

        hovered = index;
        repaint();
    }

    void paintSlot (juce::Graphics& g, int index, const Slot& slot) const
    {
        const juce::Rectangle<float> area = getSlotBounds (index).toFloat().reduced (0.0f, 1.5f);
        g.setColour (findColour (slot.isValid() ? themeControl : themeCanvas).brighter (hovered == index ? 0.12f : 0.0f));
        g.fillRoundedRectangle (area, 3.0f);
        g.setColour (findColour (themeTextDim).withAlpha (slot.isValid() ? 1.0f : 0.5f));
        g.setFont (juce::FontOptions (12.0f));
        g.drawText (juce::String (index + 1), area.withWidth (22.0f), juce::Justification::centred);
        if (!slot.isValid())
            return;

        const bool isMissing =
            isPluginType (slot.getProcessorType()) && context.engine.getSlotProcessor (context.getSelectedInsert(), index) == nullptr;
        g.setColour (findColour (isMissing ? themeWarning : (slot.isBypassed() ? themeTextDim : themeText)));
        g.drawText (getProcessorName (slot.getProcessorType()) + (isMissing ? " (" + TRANS ("missing") + ")" : juce::String()),
                    area.withTrimmedLeft (24.0f).withTrimmedRight (28.0f), juce::Justification::centredLeft);
        const juce::Rectangle<float> led = juce::Rectangle<float> (8.0f, 8.0f).withCentre ({area.getRight() - 14.0f, area.getCentreY()});
        g.setColour (findColour (slot.isBypassed() ? themeBackground : themeMeter));
        g.fillEllipse (led);
    }

    void open (int index)
    {
        if (!getInsert().getSlot (index).isValid())
        {
            showMenu (index);
            return;
        }

        juce::NullCheckedInvocation::invoke (context.openEffect, context.getSelectedInsert(), index);
    }

    void removeEffect (int index)
    {
        deletions.add ([this, index] { return getSlotBounds (index).toFloat(); });
        getInsert().clearSlot (index, context.beginEdit (TRANS ("Remove effect")));
    }

    void showMenu (int index)
    {
        const juce::Component::SafePointer<SlotRack> self (this);
        const int insertIndex = context.getSelectedInsert();
        const Slot current = getInsert().getSlot (index);
        const std::function<void (const juce::String&)> choose = [self, insertIndex, index] (const juce::String& type)
        {
            if (self == nullptr)
                return;

            UiContext& target = self->context;
            if (target.project.getInsert (insertIndex).getSlot (index).getProcessorType() != type)
            {
                target.project.getInsert (insertIndex).setSlotProcessor (index, type, target.beginEdit (TRANS ("Add effect")));
            }
            juce::NullCheckedInvocation::invoke (target.openEffect, insertIndex, index);
        };

        juce::PopupMenu effects;
        for (const BuiltinInfo& info : getBuiltins())
        {
            if (info.kind != ProcessorKind::Effect)
                continue;

            effects.addItem (info.displayName, true, current.isValid() && builtinTypeIdFrom (current.getProcessorType()) == info.typeId,
                             [choose, type = makeBuiltinProcessorType (info.typeId)] { choose (type); });
        }
        addPluginMenu (effects, Asset::Kind::Effect, [choose] (const Asset& asset) { choose (asset.value); });
        if (effects.getNumItems() == 0)
        {
            effects.addItem (TRANS ("No effects available yet"), false, false, nullptr);
        }

        juce::PopupMenu menu;
        if (!current.isValid())
        {
            menu = effects;
        }
        else
        {
            const auto call = [self, index] (void (SlotRack::*action) (int))
            {
                return [self, index, action]
                {
                    if (self != nullptr)
                    {
                        (self.getComponent()->*action) (index);
                    }
                };
            };
            menu.addItem (TRANS ("Open effect"), call (&SlotRack::open));
            menu.addItem (TRANS ("Switched on"), true, !current.isBypassed(), call (&SlotRack::toggleBypass));
            menu.addSubMenu (TRANS ("Replace with"), effects);
            menu.addSeparator();
            menu.addItem (TRANS ("Remove effect"), call (&SlotRack::removeEffect));
        }

        const juce::Rectangle<int> area = localAreaToGlobal (getSlotBounds (index));
        menu.showMenuAsync (juce::PopupMenu::Options().withTargetScreenArea (area).withParentComponent (getTopLevelComponent()));
    }

    UiContext& context;
    std::optional<bool> bypasses;
    int hovered = -1;
    DeletionEffect deletions{*this};
};

MixerView::MixerView (UiContext& c) : ModelView (c), slots (std::make_unique<SlotRack> (c))
{
    viewport.setViewedComponent (&stripContainer, false);
    viewport.setScrollBarsShown (false, true);
    viewport.setWantsKeyboardFocus (false);
    addAndMakeVisible (viewport);
    addAndMakeVisible (*slots);
    pan = std::make_unique<PanGesture> (viewport, [this] (juce::Point<float> delta)
                                        { viewport.setViewPosition (viewport.getViewPositionX() - juce::roundToInt (delta.x), 0); });
    modelChanged();
}

MixerView::~MixerView() = default;

MixerStrip* MixerView::findStrip (int index) const
{
    if (master != nullptr && master->getIndex() == index)
        return master.get();

    for (const std::unique_ptr<MixerStrip>& strip : strips)
    {
        if (strip->getIndex() == index)
            return strip.get();
    }

    return nullptr;
}

std::vector<KeyTarget> MixerView::getKeyTargets()
{
    std::vector<KeyTarget> targets;
    MixerStrip* strip = findStrip (context.getSelectedInsert());
    if (strip != nullptr)
    {
        strip->addKeyTargets (*this, targets);
    }
    slots->addKeyTargets (*this, targets);
    return targets;
}

void MixerView::renameSelectedInsert()
{
    const int selected = context.getSelectedInsert();
    MixerStrip* strip = findStrip (selected);
    if (strip == nullptr)
        return;

    showInsert (selected);
    strip->rename();
}

void MixerView::showInsert (int index)
{
    for (const std::unique_ptr<MixerStrip>& strip : strips)
    {
        if (strip->getIndex() == index)
        {
            scrollIntoView (viewport, strip->getBounds());
        }
    }
}

bool MixerView::arrowPressed (juce::Point<int> direction, const juce::ModifierKeys& mods)
{
    if (controls.isActive())
        return controls.move (direction, mods);

    if (direction.y != 0)
    {
        MixerStrip* strip = findStrip (context.getSelectedInsert());
        if (strip == nullptr)
            return false;

        showInsert (strip->getIndex());
        strip->stepVolume (static_cast<float> (-direction.y), mods);
        return true;
    }

    const int target = context.getSelectedInsert() + direction.x;
    if (!context.project.getInsert (target).isValid())
        return false;

    context.selectInsert (target);
    showInsert (target);
    return true;
}

bool MixerView::enterPressed()
{
    showInsert (context.getSelectedInsert());
    return controls.press();
}

void MixerView::paint (juce::Graphics& g)
{
    g.fillAll (findColour (themeCanvas));
    g.setColour (findColour (themePanel));
    g.fillRect (slots->getBounds());
}

void MixerView::resized()
{
    juce::Rectangle<int> area = getLocalBounds();
    slots->setBounds (area.removeFromRight (kSlotRackWidth));
    area.reduce (3, 3);
    if (master != nullptr)
    {
        master->setBounds (area.removeFromLeft (kMasterWidth));
        area.removeFromLeft (5);
    }

    viewport.setBounds (area);
    const int height = area.getHeight() - viewport.getScrollBarThickness();
    stripContainer.setSize (static_cast<int> (strips.size()) * kStripWidth, height);
    for (size_t i = 0; i < strips.size(); ++i)
    {
        strips[i]->setBounds (static_cast<int> (i) * kStripWidth, 0, kStripWidth, height);
    }
}

bool MixerView::showsValue (const juce::ValueTree& tree, const juce::Identifier& property) const
{
    return tree.hasType (ids::INSERT) && (property == ids::volume || property == ids::pan);
}

void MixerView::automationMoved() { valuesChanged(); }

void MixerView::valuesChanged()
{
    if (master != nullptr)
    {
        master->refreshValues();
    }
    for (const std::unique_ptr<MixerStrip>& strip : strips)
    {
        strip->refreshValues();
    }
}

void MixerView::modelChanged()
{
    const size_t count = context.project.getInserts().size();
    if (strips.size() + (master != nullptr ? 1 : 0) != count)
    {
        strips.clear();
        master.reset();
        for (const MixerInsert& insert : context.project.getInserts())
        {
            std::unique_ptr<MixerStrip> strip = std::make_unique<MixerStrip> (context, insert.getIndex());
            if (insert.getIndex() == 0)
            {
                master = std::move (strip);
                addAndMakeVisible (*master);
                continue;
            }

            stripContainer.addAndMakeVisible (*strip);
            strips.push_back (std::move (strip));
        }
        resized();
    }

    if (master != nullptr)
    {
        master->refresh();
    }
    for (const std::unique_ptr<MixerStrip>& strip : strips)
    {
        strip->refresh();
    }
    slots->repaint();
}
} // namespace syntra
