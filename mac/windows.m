#include "bridge.h"

// The sidebar's header in look/README.md.
static const CGFloat HeaderHeight = 52;
// How wide the design draws a window button. The system's own may differ, so they are placed by their middles.
static const CGFloat ButtonWidth = 12;

// How long a page is held for one that does not draw, such as one that hangs. Ardia waits as long.
static const CFTimeInterval HoldLimit = 0.5;

static NSMutableDictionary<NSNumber *, BloodiaWindow *> *windows;

// Lies over Blood's view, which lies over the page, and draws nothing. It hands the page every point that is the page's.
@interface BloodiaGlass : NSView
@property(weak) BloodiaWindow *owner;
@end

@interface BloodiaWindow ()
@property NSArray<NSValue *> *covers;
@property BloodiaGlass *glass;
@property(nonatomic) NSRect area;
@property bool closing;
// Whether the window should fill the whole screen. macOS takes one change at a time.
@property bool fills;
@property bool changing;
// Runs with the screen's frames while a page is held.
@property CADisplayLink *holding;
@property CFTimeInterval heldSince;
// Where the window's top left was when Blood last asked, and whether Blood is about to ask again.
@property NSPoint corner;
@property bool moving;
// Where the three window buttons go, or empty while they are hidden.
@property(nonatomic) NSRect buttons;
- (instancetype)initWithHost:(uint64_t)host ident:(uint64_t)ident;
- (void)setOwner:(ArdiaCoreWindow *)owner;
- (void)raiseOwner;
- (void)detach;
@end

@implementation BloodiaGlass
- (NSView *)hitTest:(NSPoint)point {
    NSPoint at = [self.owner.canvas convertPoint:point fromView:self.superview];
    NSView *page = panelAt(self.owner, at) ?: [self.owner pageAt:at].tab.view;
    if (!page.superview) return nil;
    return [page hitTest:[page.superview convertPoint:point fromView:self.superview]];
}
@end

@implementation BloodiaWindow
- (instancetype)initWithHost:(uint64_t)host ident:(uint64_t)ident {
    if (!(self = [super init])) return nil;
    _ident = ident;
    _pages = [NSMutableArray array];
    _held = [NSMutableArray array];
    _window = (__bridge NSWindow *)blood_mac_nswindow(host);
    _canvas = (__bridge NSView *)blood_mac_view(host);
    if (!_window || !_canvas) return nil;
    [self setOwner:unseenOwner(_window.frame)];

    _glass = [[BloodiaGlass alloc] initWithFrame:_canvas.frame];
    _glass.owner = self;
    _glass.autoresizingMask = NSViewWidthSizable | NSViewHeightSizable;
    [_canvas.superview addSubview:_glass positioned:NSWindowAbove relativeTo:_canvas];

    [NSNotificationCenter.defaultCenter addObserver:self selector:@selector(fit) name:NSWindowDidResizeNotification object:_window];
    for (NSNotificationName name in @[ NSWindowWillEnterFullScreenNotification, NSWindowWillExitFullScreenNotification ]) {
        [NSNotificationCenter.defaultCenter addObserver:self selector:@selector(screenChanges) name:name object:_window];
    }
    for (NSNotificationName name in @[ NSWindowDidEnterFullScreenNotification, NSWindowDidExitFullScreenNotification,
                                       @UI_MAC_WINDOW_DID_FAIL_TO_ENTER_FULLSCREEN_NOTIFICATION,
                                       @UI_MAC_WINDOW_DID_FAIL_TO_EXIT_FULLSCREEN_NOTIFICATION ]) {
        [NSNotificationCenter.defaultCenter addObserver:self selector:@selector(screenChanged:) name:name object:_window];
    }
    _corner = self.topLeft;
    [NSNotificationCenter.defaultCenter addObserver:self selector:@selector(moved) name:NSWindowDidMoveNotification object:_window];
    [NSNotificationCenter.defaultCenter addObserver:self selector:@selector(leftKeyboard) name:NSWindowDidResignKeyNotification object:_window];
    [NSNotificationCenter.defaultCenter addObserver:self selector:@selector(visibilityChanged:) name:NSWindowDidChangeOcclusionStateNotification object:_window];
    [self fit];
    return self;
}

- (NSPoint)topLeft { return NSMakePoint(NSMinX(_window.frame), NSMaxY(_window.frame)); }

// It comes many times while the person drags the window.
- (void)moved {
    if (_moving) return;
    _moving = true;
    dispatch_async(dispatch_get_main_queue(), ^{
        self.moving = false;
        drain();
    });
}

- (bool)visible { return _window.occlusionState & NSWindowOcclusionStateVisible; }

- (void)setOwner:(ArdiaCoreWindow *)owner {
    _owner = owner;
    owner.window.title = _window.title;
    // AppKit may take the unseen window for the one in use: when another closes, and after a drag.
    for (NSNotificationName name in @[ NSWindowDidBecomeKeyNotification, NSWindowDidBecomeMainNotification ]) {
        [NSNotificationCenter.defaultCenter addObserver:self selector:@selector(takeOver) name:name object:owner.window];
    }
}

- (void)changeOwner:(ArdiaCoreWindow *)owner {
    ArdiaCoreWindow *old = _owner;
    [NSNotificationCenter.defaultCenter removeObserver:self name:nil object:old.window];
    [_window removeChildWindow:old.window];
    [old.window orderOut:nil];
    dispatch_async(dispatch_get_main_queue(), ^{ [old close]; });
    [self setOwner:owner];
    [self fitOwner];
    [self raiseOwner];
    if (_active) [self tellActive];
}

- (void)setActive:(bool)active {
    if (_active == active) return;
    _active = active;
    [self tellActive];
}

// The keyboard is in Blood's window, so AppKit never tells the engine's own delegate of it.
- (void)tellActive {
    NSWindow *window = _owner.window;
    id<NSWindowDelegate> engine = window.delegate;
    NSNotificationName name = _active ? NSWindowDidBecomeKeyNotification : NSWindowDidResignKeyNotification;
    NSNotification *note = [NSNotification notificationWithName:name object:window];
    if (_active && [engine respondsToSelector:@selector(windowDidBecomeKey:)]) [engine windowDidBecomeKey:note];
    if (!_active && [engine respondsToSelector:@selector(windowDidResignKey:)]) [engine windowDidResignKey:note];
}

- (void)visibilityChanged:(NSNotification *)note {
    if (self.visible) dispatch_async(dispatch_get_main_queue(), ^{ drain(); });
    else [self letGoNow];
}

// AppKit puts the buttons back in its own place whenever it lays out the title bar.
- (void)fit {
    // The pages have the window's new size already, and the screen does not show it yet.
    for (BloodiaPage *page in _pages) [page layGround];
    groundViews(self);
    [self fitOwner];
    if (_window.styleMask & NSWindowStyleMaskFullScreen) return;
    NSButton *close = [_window standardWindowButton:NSWindowCloseButton];
    NSButton *shrink = [_window standardWindowButton:NSWindowMiniaturizeButton];
    NSButton *zoom = [_window standardWindowButton:NSWindowZoomButton];
    NSView *bar = close.superview.superview;
    if (!bar) return;
    NSRect frame = NSMakeRect(0, NSHeight(bar.superview.bounds) - HeaderHeight, NSWidth(bar.superview.bounds), HeaderHeight);
    if (!NSEqualRects(bar.frame, frame)) bar.frame = frame;
    CGFloat x = NSMinX(_buttons) + ButtonWidth / 2, pitch = (NSWidth(_buttons) - ButtonWidth) / 2;
    for (NSButton *button in @[ close, shrink, zoom ]) {
        NSPoint origin = NSMakePoint(x - NSWidth(button.frame) / 2, HeaderHeight - NSMidY(_buttons) - NSHeight(button.frame) / 2);
        if (!NSEqualPoints(button.frame.origin, origin)) [button setFrameOrigin:origin];
        button.hidden = NSIsEmptyRect(_buttons);
        x += pitch;
    }
}

- (bool)filled { return _window.styleMask & NSWindowStyleMaskFullScreen; }

- (void)fill:(bool)on {
    _fills = on;
    if (_changing || self.filled == on) return;
    _changing = true;
    [_window toggleFullScreen:nil];
}

// Also when the person did it, with the green button or a gesture.
- (void)screenChanges {
    if (!_changing) _fills = !self.filled;
    _changing = true;
}

- (void)screenChanged:(NSNotification *)note {
    _changing = false;
    [self fit];
    _owner.actedFullScreen = self.filled;
    tell((Notice){.kind = NoticeFilled, .window = _ident, .flags = self.filled}, nil);
    bool failed = ![note.name isEqualToString:NSWindowDidEnterFullScreenNotification]
               && ![note.name isEqualToString:NSWindowDidExitFullScreenNotification];
    if (failed) _fills = self.filled;
    else if (_fills != self.filled) dispatch_async(dispatch_get_main_queue(), ^{ [self fill:self.fills]; });
}

// The unseen window comes up only now: with nothing else on the screen macOS would give it the keyboard.
- (void)raiseOwner {
    [_window addChildWindow:_owner.window ordered:NSWindowAbove];
    [self takeOver];
}

- (void)takeOver {
    // While it closes there is nothing to take over for, and AppKit throws at a window that is off the screen.
    if (!_window.visible) return;
    [_window makeKeyWindow];
    [_window makeMainWindow];
}

// A page's own dialog takes the keyboard too, and that is still this window.
- (void)leftKeyboard {
    dispatch_async(dispatch_get_main_queue(), ^{
        for (NSWindow *key = NSApp.keyWindow; key; key = key.parentWindow) if (key == self.window) return;
        tell((Notice){.kind = NoticeBlurred, .window = self.ident}, nil);
    });
}

- (void)fitOwner {
    // A dialog of the engine's comes up in the middle of the page the person is in.
    NSRect page = [_canvas.superview convertRect:self.shown ? self.shown.frame : [self frameOf:_area] toView:nil];
    [_owner.window setFrame:[_window convertRectToScreen:page] display:NO];
}

- (NSRect)frameOf:(NSRect)area {
    // Blood measures from the top left. The content view is unflipped.
    if (NSIsEmptyRect(area)) area = _area;
    CGFloat height = NSHeight(_canvas.superview.bounds);
    return NSMakeRect(NSMinX(area), height - NSMaxY(area), NSWidth(area), NSHeight(area));
}

- (void)setArea:(NSRect)area {
    _area = area;
    for (BloodiaPage *page in [_pages arrayByAddingObjectsFromArray:_held]) {
        [page layGround];
        page.tab.view.frame = page.frame;
    }
    [self fitOwner];
}

- (void)setShown:(BloodiaPage *)page {
    _shown = page;
    [self fitOwner];
}

- (void)hold:(BloodiaPage *)page {
    [_held addObject:page];
    if (_holding) return;
    _heldSince = 0;
    _holding = [_canvas displayLinkWithTarget:self selector:@selector(screenFrame:)];
    [_holding addToRunLoop:NSRunLoop.mainRunLoop forMode:NSRunLoopCommonModes];
}

- (void)screenFrame:(CADisplayLink *)link {
    if (!_heldSince) _heldSince = link.timestamp;
    for (BloodiaPage *page in _pages) [page checkDrawn];
    if (link.timestamp - _heldSince >= HoldLimit) [self letGoNow];
    else [self letGo];
}

- (void)letGo {
    for (BloodiaPage *page in _pages) if (page.waiting) return;
    [self letGoNow];
}

- (void)letGoNow {
    [_holding invalidate];
    _holding = nil;
    for (BloodiaPage *page in _pages) page.waiting = false;
    NSArray<BloodiaPage *> *gone = [_held copy];
    [_held removeAllObjects];
    for (BloodiaPage *page in gone) [page leave];
}

- (bool)covers:(NSPoint)point {
    for (NSValue *box in _covers) if (NSMouseInRect(point, box.rectValue, YES)) return true;
    return false;
}

- (BloodiaPage *)pageAt:(NSPoint)point {
    if ([self covers:point]) return nil;
    for (BloodiaPage *page in _pages) {
        if (page.tab.view.superview && NSMouseInRect(point, NSIsEmptyRect(page.place) ? _area : page.place, YES)) return page;
    }
    return nil;
}

- (bool)headerHas:(NSPoint)point { return point.y >= 0 && point.y < HeaderHeight && ![self pageAt:point]; }

- (void)detach {
    closePicker(_window);
    closeViews(self);
    [NSNotificationCenter.defaultCenter removeObserver:self];
    [_glass removeFromSuperview];
    [self letGoNow];
    for (BloodiaPage *page in _pages) [page.tab.view removeFromSuperview];
    [_pages removeAllObjects];
    _shown = nil;
    closePages(self);
    [_window removeChildWindow:_owner.window];
    [_owner.window orderOut:nil];
    _closing = true;
    [self closeWhenEmpty];
}

// The engine's window has to outlive its pages: closing it first asks each of them again.
- (void)closeWhenEmpty {
    if (!_closing) return;
    dispatch_async(dispatch_get_main_queue(), ^{
        if (!self.closing || windowHasPages(self)) return;
        self.closing = false;
        [self.owner close];
    });
}
@end

BloodiaWindow *windowFor(NSWindow *window) {
    for (BloodiaWindow *w in windows.objectEnumerator) if (window && w.window == window) return w;
    return nil;
}

BloodiaWindow *windowOwning(ArdiaCoreWindow *owner) {
    for (BloodiaWindow *w in windows.objectEnumerator) if (w.owner == owner) return w;
    return nil;
}

BloodiaWindow *windowNumbered(uint64_t ident) { return windows[@(ident)]; }

void forgetWindows(void) { windows = nil; }

bool bloodia_open_window(uint64_t host, uint64_t ident) {
    BloodiaWindow *window = [[BloodiaWindow alloc] initWithHost:host ident:ident];
    if (!window) return false;
    // Each window comes a little below and to the right of the one before.
    static NSPoint corner;
    corner = [window.window cascadeTopLeftFromPoint:corner];
    if (!windows) windows = [NSMutableDictionary dictionary];
    windows[@(ident)] = window;
    return true;
}

// Blood calls this once its window is on the screen.
void bloodia_window_shown(uint64_t ident) { [windowNumbered(ident) raiseOwner]; }

// The screen's points count up, the window's down.
bool bloodia_window_moved(uint64_t ident, float *by, size_t count) {
    BloodiaWindow *window = windowNumbered(ident);
    if (!window || count < 2) return false;
    NSPoint was = window.corner, now = window.topLeft;
    if (NSEqualPoints(was, now)) return false;
    window.corner = now;
    by[0] = now.x - was.x;
    by[1] = was.y - now.y;
    return true;
}

bool bloodia_exposed(uint64_t ident) { return windowNumbered(ident).visible; }

// Blood closes its own window after this.
void bloodia_close_window(uint64_t ident) {
    [windowNumbered(ident) detach];
    [windows removeObjectForKey:@(ident)];
}

void bloodia_window_active(uint64_t ident, bool active) { windowNumbered(ident).active = active; }

void bloodia_fill_screen(uint64_t ident, bool on) { [windowNumbered(ident) fill:on]; }

void bloodia_place(uint64_t ident, float x, float y, float width, float height) {
    windowNumbered(ident).area = NSMakeRect(x, y, width, height);
}

// An empty box hides the window buttons. AppKit puts them back whenever it lays out the title bar, so Blood asks every turn.
void bloodia_buttons(uint64_t ident, float x, float y, float width, float height) {
    BloodiaWindow *window = windowNumbered(ident);
    window.buttons = NSMakeRect(x, y, width, height);
    [window fit];
}

void bloodia_cover(uint64_t ident, const float *boxes, size_t count) {
    NSMutableArray *areas = [NSMutableArray arrayWithCapacity:count / 4];
    for (size_t i = 0; i + 3 < count; i += 4) {
        [areas addObject:[NSValue valueWithRect:NSMakeRect(boxes[i], boxes[i + 1], boxes[i + 2], boxes[i + 3])]];
    }
    windowNumbered(ident).covers = areas;
}

void bloodia_focus_window(uint64_t ident) {
    BloodiaWindow *window = windowNumbered(ident);
    leaveViews();
    [window.window makeFirstResponder:window.canvas];
    // Update the active text input client before AppKit delivers another key.
    [NSApp updateWindows];
}
