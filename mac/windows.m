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
// Runs with the screen's frames while a page is held.
@property CADisplayLink *holding;
@property CFTimeInterval heldSince;
// Where the three window buttons go, or empty while they are hidden.
@property(nonatomic) NSRect buttons;
- (instancetype)initWithHost:(uint64_t)host ident:(uint64_t)ident;
- (void)raiseOwner;
- (void)detach;
@end

@implementation BloodiaGlass
- (NSView *)hitTest:(NSPoint)point {
    NSView *page = self.owner.shown.tab.view;
    NSPoint inside = [self.owner.canvas convertPoint:point fromView:self.superview];
    if (!page.superview || ![self.owner pageTakes:inside]) return nil;
    return [page hitTest:[page.superview convertPoint:point fromView:self.superview]];
}
@end

@implementation BloodiaWindow
- (instancetype)initWithHost:(uint64_t)host ident:(uint64_t)ident {
    if (!(self = [super init])) return nil;
    _ident = ident;
    _window = (__bridge NSWindow *)blood_mac_nswindow(host);
    _canvas = (__bridge NSView *)blood_mac_view(host);
    if (!_window || !_canvas) return nil;
    // Chromium needs an owner for its tabs, and puts a page's own dialogs over it. So it lies unseen over the page, and every
    // click goes through it.
    _owner = [[NSClassFromString(@"ArdiaCoreWindow") alloc] initWithContentRect:_window.frame];
    _owner.delegate = [BloodiaTabs shared];
    _owner.window.title = _window.title;
    _owner.window.alphaValue = 0;
    _owner.window.ignoresMouseEvents = YES;
    _owner.window.excludedFromWindowsMenu = YES;

    _glass = [[BloodiaGlass alloc] initWithFrame:_canvas.frame];
    _glass.owner = self;
    _glass.autoresizingMask = NSViewWidthSizable | NSViewHeightSizable;
    [_canvas.superview addSubview:_glass positioned:NSWindowAbove relativeTo:_canvas];

    for (NSNotificationName name in @[ NSWindowDidResizeNotification, NSWindowDidExitFullScreenNotification ]) {
        [NSNotificationCenter.defaultCenter addObserver:self selector:@selector(fit) name:name object:_window];
    }
    // AppKit may take the unseen window for the one in use: when another closes, and after a drag.
    for (NSNotificationName name in @[ NSWindowDidBecomeKeyNotification, NSWindowDidBecomeMainNotification ]) {
        [NSNotificationCenter.defaultCenter addObserver:self selector:@selector(takeOver) name:name object:_owner.window];
    }
    [NSNotificationCenter.defaultCenter addObserver:self selector:@selector(leftKeyboard) name:NSWindowDidResignKeyNotification object:_window];
    [NSNotificationCenter.defaultCenter addObserver:self selector:@selector(visibilityChanged:) name:NSWindowDidChangeOcclusionStateNotification object:_window];
    [self fit];
    return self;
}

- (void)visibilityChanged:(NSNotification *)note {
    if (_window.occlusionState & NSWindowOcclusionStateVisible) dispatch_async(dispatch_get_main_queue(), ^{ drain(); });
}

// AppKit puts the buttons back in its own place whenever it lays out the title bar.
- (void)fit {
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
    NSRect page = [_canvas.superview convertRect:self.pageFrame toView:nil];
    [_owner.window setFrame:[_window convertRectToScreen:page] display:NO];
}

- (NSRect)pageFrame {
    // Blood measures from the top left. The content view is unflipped.
    CGFloat height = NSHeight(_canvas.superview.bounds);
    return NSMakeRect(NSMinX(_area), height - NSMaxY(_area), NSWidth(_area), NSHeight(_area));
}

- (void)setArea:(NSRect)area {
    _area = area;
    self.shown.tab.view.frame = self.held.tab.view.frame = self.pageFrame;
    [self fitOwner];
}

- (void)setHeld:(BloodiaPage *)page {
    _held = page;
    if (page && !_holding) {
        _heldSince = 0;
        _holding = [_canvas displayLinkWithTarget:self selector:@selector(screenFrame:)];
        [_holding addToRunLoop:NSRunLoop.mainRunLoop forMode:NSRunLoopCommonModes];
    } else if (!page) {
        [_holding invalidate];
        _holding = nil;
    }
}

- (void)screenFrame:(CADisplayLink *)link {
    if (!_heldSince) _heldSince = link.timestamp;
    if (self.shown.drawn || link.timestamp - _heldSince >= HoldLimit) [self letGo];
}

- (void)letGo {
    BloodiaPage *page = _held;
    self.held = nil;
    [page leave];
}

- (bool)pageTakes:(NSPoint)point {
    if (!self.shown.tab.view.superview || !NSMouseInRect(point, _area, YES)) return false;
    for (NSValue *box in _covers) {
        if (NSMouseInRect(point, box.rectValue, YES)) return false;
    }
    return true;
}

- (bool)headerHas:(NSPoint)point { return point.y >= 0 && point.y < HeaderHeight && ![self pageTakes:point]; }

- (void)detach {
    [NSNotificationCenter.defaultCenter removeObserver:self];
    [_glass removeFromSuperview];
    [self letGo];
    [self.shown.tab.view removeFromSuperview];
    self.shown = nil;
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

bool bloodia_exposed(uint64_t ident) { return windowNumbered(ident).window.occlusionState & NSWindowOcclusionStateVisible; }

// Blood closes its own window after this.
void bloodia_close_window(uint64_t ident) {
    [windowNumbered(ident) detach];
    [windows removeObjectForKey:@(ident)];
}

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
    [window.window makeFirstResponder:window.canvas];
    // Update the active text input client before AppKit delivers another key.
    [NSApp updateWindows];
}
