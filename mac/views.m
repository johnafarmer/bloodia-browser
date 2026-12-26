#include "bridge.h"

// Pages that extensions bring: the popup of a button, which lies above all else in the window, and side panels, which lie among
// the web pages, below what Blood draws. `app` says where each one goes.

// The engine's first picture is empty, small and bright. It tells the page's size before the page's own picture is there, and
// nothing says when that comes. So a popup comes up this many of the screen's frames after its first size. Blood paints a side
// panel's place as long after its page was loaded.
static const int DrawFrames = 3;

@interface BloodiaView : NSObject
@property uint64_t ident;
@property(weak) BloodiaWindow *window;
@property ArdiaCoreTab *tab;
// The room the page has. What is larger is cut off.
@property NSView *room;
// Where `app` wants it, as Blood counts.
@property NSRect place;
@property bool panel, placed, typing;
@property CADisplayLink *drawing;
@property int frames;
// The color `layGround` last put behind a side panel.
@property id ground;
@end

static NSMutableDictionary<NSNumber *, BloodiaView *> *views;

@implementation BloodiaView
- (void)tab:(id)tab preferredSizeDidChange:(NSSize)size {
    uint32_t width = (uint32_t)MIN(MAX(ceil(size.width), 0), 0xFFFF), height = (uint32_t)MIN(MAX(ceil(size.height), 0), 0xFFFF);
    tell((Notice){.kind = NoticeViewSized, .value = _ident, .flags = width << 16 | height}, nil);
    if (_frames) return;
    // Out of sight it gets a head start.
    [_room setFrameSize:size];
    [self waitForFrames];
}

- (void)tabDidCommitDocument:(id)tab { if (_panel && !_frames) [self waitForFrames]; }

- (void)waitForFrames {
    _frames = 1;
    _drawing = [_window.canvas displayLinkWithTarget:self selector:@selector(screenFrame:)];
    [_drawing addToRunLoop:NSRunLoop.mainRunLoop forMode:NSRunLoopCommonModes];
}

- (void)screenFrame:(CADisplayLink *)link {
    if (++_frames <= DrawFrames) return;
    [_drawing invalidate];
    _drawing = nil;
    [self settle];
    if (!_panel) return;
    tell((Notice){.kind = NoticeViewSized, .value = _ident}, nil);
    // Before its page was there, nothing could take the keyboard.
    if (_typing) [self focus];
}

// Puts it where it belongs, a popup only once it is drawn. Until then only its size changes.
- (void)settle {
    if (!_placed) return;
    if (_panel) _ground = layGround(_tab, _ground);
    if (_drawing && !_panel) [_room setFrameSize:_place.size];
    else _room.frame = [_window frameOf:_place];
}

// It closed itself, or its extension, its renderer or its window is gone.
- (void)tabWillClose:(id)tab {
    [self leave];
    tell((Notice){.kind = NoticeViewClosed, .value = _ident}, nil);
}

- (void)focus {
    [_tab focus];
    // Update the active text input client before AppKit delivers another key.
    [NSApp updateWindows];
}

// The engine may be in the middle of a call to the page, to its view or to this, so all of them stay until it has returned.
- (void)leave {
    dispatch_async(dispatch_get_main_queue(), ^{ (void)self; });
    [_drawing invalidate];
    _drawing = nil;
    _tab.delegate = nil;
    [_tab noteShownByHost:NO];
    [_room removeFromSuperview];
    [views removeObjectForKey:@(_ident)];
}
@end

void bloodia_open_view(uint64_t ident, uint64_t window, uint64_t page, const uint8_t *address, size_t length, bool panel) {
    BloodiaPage *from = pageNumbered(page);
    BloodiaView *view = [BloodiaView new];
    view.ident = ident;
    view.window = windowNumbered(window);
    view.panel = panel;
    if (from.tab && from.window == view.window) {
        // The engine opens a popup for the page that is active. A side panel takes any, and may be for the other page of a pair.
        if (panel ? !from.window.shown : from.window.shown != from) [from comeForward];
        view.tab = [from.window.owner openExtensionView:text(address, length) profile:from.tab.profile kind:panel ? @"sidePanel" : @"popup"];
    }
    if (!view.tab) return tell((Notice){.kind = NoticeViewClosed, .value = ident, .flags = 1}, nil);
    if (!views) views = [NSMutableDictionary dictionary];
    views[@(ident)] = view;
    view.tab.delegate = view;
    // It waits past the window's edge, but in it and not hidden, so that the engine lays it out and draws it.
    NSView *shown = view.tab.view, *over = view.window.canvas.superview;
    view.room = [[NSView alloc] initWithFrame:NSMakeRect(-1000, 0, 25, 25)];
    view.room.clipsToBounds = YES;
    if (panel) {
        view.tab.contentsBackgroundColor = pageGround();
        view.room.autoresizingMask = NSViewMinXMargin | NSViewHeightSizable;
    } else {
        view.room.identifier = @UI_MAC_ABOVE_OVERLAY;
        // Blood measures from the top left.
        view.room.autoresizingMask = NSViewMaxXMargin | NSViewMinYMargin;
    }
    shown.frame = view.room.bounds;
    shown.autoresizingMask = NSViewWidthSizable | NSViewHeightSizable;
    shown.hidden = NO;
    [view.room addSubview:shown];
    [over addSubview:view.room positioned:panel ? NSWindowBelow : NSWindowAbove relativeTo:panel ? view.window.canvas : nil];
    [view.tab noteInShownSlot];
    [view.tab noteShownByHost:YES];
}

void bloodia_place_view(uint64_t ident, float x, float y, float width, float height) {
    BloodiaView *view = views[@(ident)];
    bool first = !view.placed;
    view.placed = true;
    view.place = NSMakeRect(x, y, width, height);
    if (view.room.hidden) {
        // A page that the window showed meanwhile may still hold the screen, and the panel goes over that.
        [view.room.superview addSubview:view.room positioned:NSWindowBelow relativeTo:view.window.canvas];
        view.room.hidden = NO;
        [view.tab noteShownByHost:YES];
    }
    [view settle];
    // When it was given the keyboard, the engine may have had nothing yet that could take it.
    if (view.typing && first && !view.panel) [view focus];
}

void bloodia_hide_view(uint64_t ident) {
    BloodiaView *view = views[@(ident)];
    if (!view || view.room.hidden) return;
    [view.tab noteShownByHost:NO];
    view.room.hidden = YES;
}

void bloodia_focus_view(uint64_t ident) {
    leaveViews();
    views[@(ident)].typing = true;
    [views[@(ident)] focus];
}

// Nothing more is told about it.
void bloodia_close_view(uint64_t ident) {
    BloodiaView *view = views[@(ident)];
    [view leave];
    [view.tab closeNow];
}

void closeViews(BloodiaWindow *window) {
    for (BloodiaView *view in views.allValues) if (view.window == window) bloodia_close_view(view.ident);
}

static BloodiaView *panelViewAt(BloodiaWindow *window, NSPoint point) {
    if (!views.count || [window covers:point]) return nil;
    for (BloodiaView *view in views.objectEnumerator) {
        if (view.window == window && view.panel && view.placed && !view.room.hidden && NSMouseInRect(point, view.place, YES)) return view;
    }
    return nil;
}

NSView *panelAt(BloodiaWindow *window, NSPoint point) { return panelViewAt(window, point).tab.view; }

bool pressesView(BloodiaWindow *window, NSEvent *event) {
    BloodiaView *pressed = nil;
    for (BloodiaView *view in views.objectEnumerator) {
        NSPoint at = [view.room convertPoint:event.locationInWindow fromView:nil];
        if (view.window == window && !view.panel && NSMouseInRect(at, view.room.bounds, NO)) pressed = view;
    }
    if (!pressed) pressed = panelViewAt(window, [window.canvas convertPoint:event.locationInWindow fromView:nil]);
    if (pressed) tell((Notice){.kind = NoticeViewPressed, .value = pressed.ident}, nil);
    return pressed;
}

void leaveViews(void) {
    for (BloodiaView *view in views.objectEnumerator) view.typing = false;
}

void groundViews(BloodiaWindow *window) {
    for (BloodiaView *view in views.objectEnumerator) if (view.window == window && view.panel) view.ground = layGround(view.tab, view.ground);
}

void colorViews(void) {
    for (BloodiaView *view in views.objectEnumerator) if (view.panel) view.tab.contentsBackgroundColor = pageGround();
}

void forgetViews(void) {
    for (BloodiaView *view in views.allValues) [view leave];
    views = nil;
}
