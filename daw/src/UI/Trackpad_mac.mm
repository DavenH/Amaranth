#import <AppKit/AppKit.h>

#include "UI/Trackpad.h"

namespace Daw {

Trackpad::Trackpad(juce::ComponentPeer& peer, PinchAxis& axis) {
    auto* view = (__bridge NSView*) peer.getNativeHandle();
    view.allowedTouchTypes |= NSTouchTypeMaskIndirect;
    // Observe the touch pair only. JUCE still delivers magnification, position and modifiers.
    monitor = (__bridge void*) [NSEvent addLocalMonitorForEventsMatchingMask:NSEventMaskGesture
            handler:^NSEvent*(NSEvent* event) {
        if ((event.window ?: NSApp.keyWindow) != view.window) {
            return event;
        }
        auto* touches = [event touchesMatchingPhase:NSTouchPhaseTouching inView:nil];
        if (touches.count != 2) {
            axis.reset();
            return event;
        }
        auto* pair = touches.allObjects;
        NSTouch* a = pair.firstObject;
        NSTouch* b = pair.lastObject;
        if (a.phase == NSTouchPhaseBegan || b.phase == NSTouchPhaseBegan) {
            axis.reset();
        }
        const auto size = a.deviceSize;
        axis.observe({ (float) ((a.normalizedPosition.x - b.normalizedPosition.x) * size.width),
                (float) ((a.normalizedPosition.y - b.normalizedPosition.y) * size.height) });
        return event;
    }];
}

Trackpad::~Trackpad() {
    if (monitor) {
        [NSEvent removeMonitor:(__bridge id) monitor];
    }
}

}
