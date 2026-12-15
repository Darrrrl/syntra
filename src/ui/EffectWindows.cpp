#include "ui/EffectWindows.h"

#include "ui/EffectEditor.h"
#include "ui/PluginLibrary.h"
#include "ui/PluginView.h"

namespace syntra
{
namespace
{
    constexpr int kCascade = 28;
    constexpr int kTooltipDelayMs = 600;
    constexpr int kLargestWidth = 4000;
    constexpr int kLargestHeight = 3000;

    bool isEditingKey (const juce::KeyPress& key)
    {
        const juce::juce_wchar letter = juce::CharacterFunctions::toUpperCase (static_cast<juce::juce_wchar> (key.getKeyCode()));
        const bool editsSelection = key.getModifiers().isCommandDown() && juce::String ("CXVADB").containsChar (letter);
        return editsSelection || key.isKeyCode (juce::KeyPress::deleteKey) || key.isKeyCode (juce::KeyPress::backspaceKey) ||
               key.isKeyCode (juce::KeyPress::F2Key);
    }
} // namespace

class EffectWindows::Window final : public juce::DocumentWindow
{
public:
    Window (EffectWindows& o, std::unique_ptr<ProcessorView> newEditor)
        : DocumentWindow (newEditor->getTitle(), o.owner.findColour (themePanel), DocumentWindow::closeButton, false)
        , windows (o)
        , editor (*newEditor)
        , tooltips (this, kTooltipDelayMs)
    {
        setUsingNativeTitleBar (true);
        editor.onRemoved = [this] { close(); };
        editor.onTitleChanged = [this] { setName (editor.getTitle()); };
        editor.onSizeNeeded = [this] { fitContent(); };
        setContentOwned (newEditor.release(), false);
        fitContent();
    }

    ProcessorView& getEditor() const { return editor; }
    bool isClosed() const { return closed; }

    void close()
    {
        closed = true;
        windows.triggerAsyncUpdate();
    }

    void show()
    {
        if (!isOnDesktop())
        {
            Component::addToDesktop (
                juce::DesktopWindowOptions().withStyleFlags (getDesktopWindowStyleFlags()).withAssociatedComponent (&windows.owner));
        }
        setVisible (true);
        toFront (true);
    }

    juce::Point<int> getFramePosition() const
    {
        const juce::ComponentPeer* peer = getPeer();
        const juce::ComponentPeer::OptionalBorderSize frame =
            peer != nullptr ? peer->getFrameSizeIfPresent() : juce::ComponentPeer::OptionalBorderSize();
        return frame ? getPosition() - juce::Point<int> (frame->getLeft(), frame->getTop()) : getPosition();
    }

    void closeButtonPressed() override { close(); }

    bool keyPressed (const juce::KeyPress& key) override
    {
        if (handleKey (key) || isEditingKey (key))
            return true;

        return windows.onKeyPressed != nullptr && windows.onKeyPressed (key);
    }

    bool keyStateChanged (bool isDown) override { return windows.onKeyStateChanged != nullptr && windows.onKeyStateChanged (isDown); }

private:
    void fitContent()
    {
        const juce::Rectangle<int> size = editor.getPreferredSize();
        const juce::BorderSize<int> border = getContentComponentBorder();
        const juce::Rectangle<int> smallest = editor.getSmallestSize();
        setResizable (editor.isResizable(), false);
        setResizeLimits (smallest.getWidth(), smallest.getHeight(), juce::jmax (kLargestWidth, smallest.getWidth()),
                         juce::jmax (kLargestHeight, smallest.getHeight()));
        setSize (size.getWidth() + border.getLeftAndRight(), size.getHeight() + border.getTopAndBottom());
    }

    bool handleKey (const juce::KeyPress& key)
    {
        if (key.isKeyCode (juce::KeyPress::tabKey))
        {
            editor.stepKeyCursor (key.getModifiers().isShiftDown() ? -1 : 1);
            return true;
        }
        if (key == juce::KeyPress::returnKey)
            return editor.enterPressed();
        if (key == juce::KeyPress::escapeKey)
        {
            if (!editor.escapePressed())
            {
                close();
            }
            return true;
        }

        const std::array<std::pair<int, juce::Point<int>>, 4> arrows{{{juce::KeyPress::leftKey, {-1, 0}},
                                                                      {juce::KeyPress::rightKey, {1, 0}},
                                                                      {juce::KeyPress::upKey, {0, -1}},
                                                                      {juce::KeyPress::downKey, {0, 1}}}};
        for (const std::pair<int, juce::Point<int>>& arrow : arrows)
        {
            if (key.isKeyCode (arrow.first))
                return editor.arrowPressed (arrow.second, key.getModifiers());
        }

        return false;
    }

    EffectWindows& windows;
    ProcessorView& editor;
    juce::TooltipWindow tooltips;
    bool closed = false;
};

EffectWindows::EffectWindows (UiContext& c, juce::Component& o) : context (c), owner (o) {}

EffectWindows::~EffectWindows() { cancelPendingUpdate(); }

int EffectWindows::getNumOpen() const { return static_cast<int> (windows.size()); }

juce::String EffectWindows::getProcessorType (const ProcessorPlace& place) const
{
    if (place.insert < 0)
    {
        const Channel channel = context.project.findChannel (place.channelId);
        return channel.isValid() ? channel.getProcessorType() : juce::String();
    }

    const MixerInsert insert = context.project.getInsert (place.insert);
    const Slot slot = insert.isValid() ? insert.getSlot (place.slot) : Slot();
    return slot.isValid() ? slot.getProcessorType() : juce::String();
}

void EffectWindows::open (const ProcessorPlace& place)
{
    const juce::String type = getProcessorType (place);
    const bool isPlugin = isPluginType (type);
    if (type.isEmpty() || (!isPlugin && place.insert < 0))
        return;
    if (!isPlugin)
    {
        show (place, type);
        return;
    }

    juce::MessageManager::callAsync (
        [self = juce::WeakReference<EffectWindows> (this), place, type]
        {
            if (self != nullptr && self->getProcessorType (place) == type)
            {
                self->show (place, type);
            }
        });
}

void EffectWindows::show (const ProcessorPlace& place, const juce::String& type)
{
    for (const std::unique_ptr<Window>& window : windows)
    {
        if (window->isClosed() || window->getEditor().getPlace() != place)
            continue;
        if (window->getEditor().shows (type))
        {
            window->show();
            return;
        }

        window->close();
    }

    std::unique_ptr<ProcessorView> view;
    if (isPluginType (type))
    {
        view = std::make_unique<PluginView> (context, place);
    }
    else
    {
        view = std::make_unique<EffectEditor> (context, place.insert, place.slot);
    }

    std::unique_ptr<Window> window = std::make_unique<Window> (*this, std::move (view));
    const std::map<ProcessorPlace, juce::Point<int>>::const_iterator remembered = positions.find (place);
    if (remembered != positions.end())
    {
        window->setTopLeftPosition (remembered->second);
    }
    else
    {
        const int shift = (getNumOpen() % 8) * kCascade;
        const juce::Rectangle<int> area = owner.getScreenBounds();
        window->setTopLeftPosition (area.getCentreX() - window->getWidth() / 2 + shift, area.getY() + area.getHeight() / 8 + shift);
    }
    window->show();
    windows.push_back (std::move (window));
}

void EffectWindows::setHidden (bool shouldHide)
{
    hidden = shouldHide;
    updateVisibility();
}

void EffectWindows::setDialogOpen (bool isOpen)
{
    dialogOpen = isOpen;
    updateVisibility();
}

void EffectWindows::updateVisibility()
{
    for (const std::unique_ptr<Window>& window : windows)
    {
        window->setVisible (!hidden && !dialogOpen);
    }
}

void EffectWindows::handleAsyncUpdate()
{
    for (const std::unique_ptr<Window>& window : windows)
    {
        if (window->isClosed())
        {
            window->getEditor().aboutToClose();
            positions[window->getEditor().getPlace()] = window->getFramePosition();
        }
    }
    windows.erase (
        std::remove_if (windows.begin(), windows.end(), [] (const std::unique_ptr<Window>& window) { return window->isClosed(); }),
        windows.end());
}
} // namespace syntra
