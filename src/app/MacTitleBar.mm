#include "MacTitleBar.h"

#import <AppKit/AppKit.h>

namespace syntra
{
int integrateTitleBar (void* nativeView)
{
    NSWindow* window = [(NSView*) nativeView window];
    window.styleMask |= NSWindowStyleMaskFullSizeContentView;
    window.titleVisibility = NSWindowTitleHidden;
    window.titlebarAppearsTransparent = YES;
    if (@available (macOS 11.0, *))
        window.titlebarSeparatorStyle = NSTitlebarSeparatorStyleNone;

    NSButton* zoom = [window standardWindowButton:NSWindowZoomButton];
    const NSRect frame = [zoom convertRect:zoom.bounds toView:nil];
    return static_cast<int> (NSMaxX (frame)) + 12;
}

void dragTitleBar (void* nativeView)
{
    NSWindow* window = [(NSView*) nativeView window];
    NSEvent* event = NSApp.currentEvent;
    if (event.type != NSEventTypeLeftMouseDown || event.window != window)
        return;

    if (event.clickCount == 2)
        [window performZoom:nil];
    else
        [window performWindowDragWithEvent:event];
}
} // namespace syntra
