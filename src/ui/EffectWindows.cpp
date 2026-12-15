#include "ui/EffectWindows.h"

namespace syntra
{
namespace
{
    constexpr int kCascade = 28;
    constexpr int kTooltipDelayMs = 600;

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
    Window (EffectWindows& o, std::unique_ptr<EffectEditor> newEditor)
        : DocumentWindow (newEditor->getTitle(), o.owner.findColour (themePanel), DocumentWindow::closeButton, false)
        , windows (o)
        , editor (*newEditor)
        , tooltips (this, kTooltipDelayMs)
    {
        setUsingNativeTitleBar (true);
        setResizable (true, false);
        editor.onRemoved = [this] { close(); };
        editor.onTitleChanged = [this] { setName (editor.getTitle()); };
        editor.onSizeNeeded = [this] { fitContent(); };
        setContentOwned (newEditor.release(), false);
        fitContent();
    }

    EffectEditor& getEditor() const { return editor; }
    bool isClosed() const { return closed; }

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
        setResizeLimits (size.getWidth() * 2 / 3, size.getHeight() * 2 / 3, 4000, 3000);
        setSize (size.getWidth() + border.getLeftAndRight(), size.getHeight() + border.getTopAndBottom());
    }

    void close()
    {
        closed = true;
        windows.triggerAsyncUpdate();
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
    EffectEditor& editor;
    juce::TooltipWindow tooltips;
    bool closed = false;
};

EffectWindows::EffectWindows (UiContext& c, juce::Component& o) : context (c), owner (o) {}

EffectWindows::~EffectWindows() { cancelPendingUpdate(); }

int EffectWindows::getNumOpen() const { return static_cast<int> (windows.size()); }

void EffectWindows::open (int insert, int slot)
{
    const MixerInsert target = context.project.getInsert (insert);
    if (!target.isValid() || !target.getSlot (slot).isValid())
        return;

    for (const std::unique_ptr<Window>& window : windows)
    {
        if (window->getEditor().getInsert() == insert && window->getEditor().getSlot() == slot && !window->isClosed())
        {
            window->show();
            return;
        }
    }

    std::unique_ptr<Window> window = std::make_unique<Window> (*this, std::make_unique<EffectEditor> (context, insert, slot));
    const std::map<std::pair<int, int>, juce::Point<int>>::const_iterator remembered = positions.find ({insert, slot});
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
            positions[{window->getEditor().getInsert(), window->getEditor().getSlot()}] = window->getFramePosition();
        }
    }
    windows.erase (
        std::remove_if (windows.begin(), windows.end(), [] (const std::unique_ptr<Window>& window) { return window->isClosed(); }),
        windows.end());
}
} // namespace syntra
