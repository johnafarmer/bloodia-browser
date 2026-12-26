#include "bridge.h"

static id monitor;

// Chromium asks which keys are reserved when resolving accelerators.
// Only the window's local event monitor actually delivers the press.
bool routeKey(BloodiaWindow *window, NSString *plain, NSEventModifierFlags flags, uint32_t stage) {
    if (!window || plain.length != 1) return false;
    uint32_t mods = ((flags & NSEventModifierFlagCommand) ? 1 : 0)
                  | ((flags & NSEventModifierFlagShift) ? 2 : 0)
                  | ((flags & NSEventModifierFlagOption) ? 4 : 0)
                  | ((flags & NSEventModifierFlagControl) ? 8 : 0);
    return takesKey(window, [plain.lowercaseString characterAtIndex:0], mods, stage);
}

bool routeEvent(NSEvent *event, uint32_t stage) {
    if (event.type != NSEventTypeKeyDown) return false;
    // Arrows, paging and function keys have names of their own only here. Without modifiers they come out as control codes.
    NSString *named = event.charactersIgnoringModifiers, *base = [event charactersByApplyingModifiers:0];
    bool special = named.length && [named characterAtIndex:0] >= NSUpArrowFunctionKey && [named characterAtIndex:0] <= 0xF8FF;
    return routeKey(windowFor(event.window), special || !base.length ? named : base, event.modifierFlags, stage);
}

static NSEvent *pressed(BloodiaWindow *window, NSEvent *event) {
    if (pressesView(window, event)) {
        drain();
        return event;
    }
    NSPoint p = [window.canvas convertPoint:event.locationInWindow fromView:nil];
    BloodiaPage *page = [window pageAt:p];
    if (page) {
        tell((Notice){.kind = NoticePressed, .page = page.ident, .window = window.ident}, nil);
        drain();
        return event;
    }
    NSView *buttons = [window.window standardWindowButton:NSWindowCloseButton].superview;
    NSView *hit = [buttons hitTest:[buttons.superview convertPoint:event.locationInWindow fromView:nil]];
    bool onButton = [hit isKindOfClass:NSButton.class];
    if (event.type != NSEventTypeLeftMouseDown || onButton || ![window headerHas:p] || !headerIsFree(window)) return event;
    // The press ends here, so it has to do what AppKit does with one: bring this window forward.
    [window.window makeKeyAndOrderFront:nil];
    if (event.clickCount == 2) [window.window performZoom:nil];
    else [window.window performWindowDragWithEvent:event];
    return nil;
}

@interface BloodiaMenu : NSObject
+ (instancetype)shared;
@end

@implementation BloodiaMenu
+ (instancetype)shared {
    static BloodiaMenu *shared;
    if (!shared) shared = [BloodiaMenu new];
    return shared;
}
- (void)askToQuit:(id)sender { tell((Notice){.kind = NoticeQuitAsked}, nil); }
@end

void installInput(void) {
    // Let AppKit find the page's actual first responder for standard editing.
    NSMenu *bar = NSApp.mainMenu ?: [NSMenu new];
    if (!bar.numberOfItems) [bar addItemWithTitle:@"Bloodia" action:NULL keyEquivalent:@""].submenu = [NSMenu new];
    // The key itself is Bloodia's own shortcut and never reaches the menu while a window is open.
    NSMenu *own = bar.itemArray[0].submenu;
    [own addItemWithTitle:@"Quit Bloodia" action:@selector(askToQuit:) keyEquivalent:@"q"].target = [BloodiaMenu shared];
    NSMenu *edit = [[NSMenu alloc] initWithTitle:@"Edit"];
    [edit addItemWithTitle:@"Undo" action:@selector(undo:) keyEquivalent:@"z"];
    [edit addItem:[NSMenuItem separatorItem]];
    [edit addItemWithTitle:@"Cut" action:@selector(cut:) keyEquivalent:@"x"];
    [edit addItemWithTitle:@"Copy" action:@selector(copy:) keyEquivalent:@"c"];
    [edit addItemWithTitle:@"Paste" action:@selector(paste:) keyEquivalent:@"v"];
    [edit addItemWithTitle:@"Select All" action:@selector(selectAll:) keyEquivalent:@"a"];
    [bar addItemWithTitle:@"Edit" action:NULL keyEquivalent:@""].submenu = edit;
    NSApp.mainMenu = bar;

    NSMutableIndexSet *taken = [NSMutableIndexSet indexSet];
    NSEventMask presses = NSEventMaskLeftMouseDown | NSEventMaskRightMouseDown | NSEventMaskOtherMouseDown;
    monitor = [NSEvent addLocalMonitorForEventsMatchingMask:presses | NSEventMaskKeyDown | NSEventMaskKeyUp
        handler:^NSEvent *(NSEvent *event) {
            if (event.type == NSEventTypeKeyUp && [taken containsIndex:event.keyCode]) {
                [taken removeIndex:event.keyCode];
                return nil;
            }
            BloodiaWindow *window = windowFor(event.window);
            if (!window || event.type == NSEventTypeKeyUp) return event;
            if (event.type != NSEventTypeKeyDown) return pressed(window, event);
            // Finish a handoff before the next key, even within a burst.
            // Keep the initiating key's repeats and release out of the other field.
            if (event.isARepeat && [taken containsIndex:event.keyCode]) return nil;
            [taken removeIndex:event.keyCode];
            NSWindow *shown = window.window;
            NSView *canvas = window.canvas;
            if (shown.firstResponder == canvas) {
                // Blood fields handle their own editing keys and input methods.
                [canvas keyDown:event];
                if (shown.firstResponder != canvas || !shown.keyWindow) [taken addIndex:event.keyCode];
                return nil;
            }
            if (!routeEvent(event, KeyPressedFirst)) return event;
            [taken addIndex:event.keyCode];
            drain();
            return nil;
        }];
}

void removeInput(void) {
    if (monitor) [NSEvent removeMonitor:monitor];
    monitor = nil;
}
