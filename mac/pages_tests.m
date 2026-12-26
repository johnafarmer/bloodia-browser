// The pages' and windows' own rules over a stand-in for the engine. Build as a separate executable with pages.m,
// views.m and windows.m. It opens one window for a second.
#include "bridge.h"
#include <assert.h>

void bloodia_open_page(uint64_t, uint64_t, const uint8_t *, size_t, const uint8_t *, size_t, uint64_t, uint64_t);
void bloodia_show(uint64_t);
void bloodia_hide(uint64_t);
void bloodia_close_page(uint64_t);
bool bloodia_open_window(uint64_t, uint64_t);
void bloodia_place(uint64_t, float, float, float, float);
void bloodia_place_pane(uint64_t, float, float, float, float);
void bloodia_window_active(uint64_t, bool);
void bloodia_close_window(uint64_t);
void bloodia_cover(uint64_t, const float *, size_t);
void bloodia_page_color(uint32_t);
void bloodia_focus(uint64_t);
void bloodia_focus_window(uint64_t);
void bloodia_open_view(uint64_t, uint64_t, uint64_t, const uint8_t *, size_t, bool);
void bloodia_hide_view(uint64_t);
void bloodia_place_view(uint64_t, float, float, float, float);
void bloodia_focus_view(uint64_t);
void bloodia_close_view(uint64_t);

@interface NSObject (BloodiaPage)
- (void)tabDidChangeURL:(id)tab;
- (void)tab:(id)tab preferredSizeDidChange:(NSSize)size;
- (void)tabWillClose:(id)tab;
- (void)tabDidCommitDocument:(id)tab;
@end
@interface BloodiaTabs (Engine)
- (void)window:(ArdiaCoreWindow *)owner didInsertTab:(ArdiaCoreTab *)tab opener:(ArdiaCoreTab *)opener disposition:(NSString *)how;
- (void)window:(id)owner didRemoveTab:(ArdiaCoreTab *)tab;
@end

@interface TestWindow : NSWindow
@property bool unseen;
@end
@implementation TestWindow
- (NSWindowOcclusionState)occlusionState { return self.unseen ? 0 : NSWindowOcclusionStateVisible; }
- (void)becomeUnseen:(bool)unseen {
    self.unseen = unseen;
    [NSNotificationCenter.defaultCenter postNotificationName:NSWindowDidChangeOcclusionStateNotification object:self];
}
@end

// Blood's view counts from the top.
@interface TestCanvas : NSView
@end
@implementation TestCanvas
- (BOOL)isFlipped { return YES; }
@end

@interface TestView : NSView
@end
@implementation TestView
@end

// What the engine hears of its unseen window.
@interface TestEngineDelegate : NSObject <NSWindowDelegate>
@property NSString *heard;
@end
@implementation TestEngineDelegate
- (void)windowDidBecomeKey:(NSNotification *)note { self.heard = [self.heard ?: @"" stringByAppendingString:@"+"]; }
- (void)windowDidResignKey:(NSNotification *)note { self.heard = [self.heard ?: @"" stringByAppendingString:@"-"]; }
@end

// The engine's name for the view around a page.
@interface WebContentsViewCocoa : NSView
@end
@implementation WebContentsViewCocoa
@end

@implementation ArdiaCoreProfile
@end
@implementation ArdiaCorePageView
+ (BOOL)isPageView:(NSView *)view { return [view isKindOfClass:TestView.class]; }
+ (BOOL)isEditingText:(NSView *)view { return NO; }
@end

@interface ArdiaCoreTab ()
@property(readwrite) NSView *view;
@property(readwrite) NSString *title;
@property(readwrite) NSArray<NSDictionary *> *navigationEntries;
@property CALayer *frameLayer;
@property bool closed;
@property int focused;
@property bool shownByHost;
@end
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wincomplete-implementation"
@implementation ArdiaCoreTab
- (instancetype)init {
    self = [super init];
    self.view = [[WebContentsViewCocoa alloc] initWithFrame:NSMakeRect(0, 0, 100, 100)];
    TestView *inner = [[TestView alloc] initWithFrame:self.view.bounds];
    CALayer *tree = [CALayer layer];
    inner.layer = [CALayer layer];
    inner.wantsLayer = YES;
    self.frameLayer = [CALayer layer];
    [tree addSublayer:self.frameLayer];
    [inner.layer addSublayer:tree];
    [self.view addSubview:inner];
    [self draw];
    return self;
}
// The engine puts a new picture in the layer each time it draws.
- (void)draw {
    self.frameLayer.contents = [[NSImage alloc] initWithSize:NSMakeSize(8, 8)];
}
- (void)arriveAt:(NSString *)url title:(NSString *)title {
    self.navigationEntries = @[ @{ @"committed" : @YES, @"url" : url } ];
    self.title = title;
    [self.delegate tabDidChangeURL:self];
}
- (void)loadIfNeeded {}
- (void)noteInShownSlot {}
- (void)noteShownByHost:(BOOL)shown { self.shownByHost = shown; }
- (void)closeNow { self.closed = true; }
- (void)focus { self.focused++; }
@end

static NSMutableArray<ArdiaCoreTab *> *tabs;
static ArdiaCoreTab *popup;
@interface ArdiaCoreWindow ()
@property NSArray<ArdiaCoreTab *> *holds;
@property bool closed;
@end
@implementation ArdiaCoreWindow
- (NSArray<ArdiaCoreTab *> *)tabsForProfile:(ArdiaCoreProfile *)profile { return self.holds; }
- (void)close { self.closed = true; }
- (instancetype)initWithContentRect:(NSRect)rect {
    self = [super init];
    _window = [[NSWindow alloc] initWithContentRect:rect styleMask:0 backing:NSBackingStoreBuffered defer:YES];
    _window.releasedWhenClosed = NO;
    return self;
}
- (ArdiaCoreTab *)openTab:(NSString *)url profile:(ArdiaCoreProfile *)profile foreground:(BOOL)foreground {
    [tabs addObject:[ArdiaCoreTab new]];
    return tabs.lastObject;
}
- (void)activateTab:(ArdiaCoreTab *)tab {}
- (ArdiaCoreTab *)openExtensionView:(NSString *)url profile:(ArdiaCoreProfile *)profile kind:(NSString *)kind {
    if (![url hasPrefix:@"chrome-extension:"] || ![@[ @"popup", @"sidePanel" ] containsObject:kind]) return nil;
    popup = [ArdiaCoreTab new];
    popup.view.hidden = YES;
    return popup;
}
@end
#pragma clang diagnostic pop

// What pages.m and windows.m need of the rest of the bridge.
static NSMutableArray<NSString *> *told;
static TestWindow *window;
static NSView *canvas;
static NSMutableArray<NSValue *> *arrivals;
static NSMutableArray<NSString *> *viewNews;
void tell(Notice notice, NSData *text) {
    if (notice.kind == NoticeArrived) [arrivals addObject:[NSValue valueWithBytes:&notice objCType:@encode(Notice)]];
    if (notice.kind == NoticeViewSized) [viewNews addObject:[NSString stringWithFormat:@"%llu is %ux%u", notice.value, notice.flags >> 16, notice.flags & 0xFFFF]];
    if (notice.kind == NoticeViewPressed) [viewNews addObject:[NSString stringWithFormat:@"%llu pressed", notice.value]];
    if (notice.kind == NoticeViewClosed) [viewNews addObject:[NSString stringWithFormat:notice.flags ? @"%llu failed" : @"%llu closed", notice.value]];
    if (notice.kind != NoticeCommitted && notice.kind != NoticeTitled) return;
    [told addObject:[[NSString alloc] initWithData:text ?: [NSData data] encoding:NSUTF8StringEncoding]];
}
void drain(void) { reportPages(); }
NSData *utf8(NSString *text) { return [text dataUsingEncoding:NSUTF8StringEncoding]; }
NSString *text(const uint8_t *bytes, size_t length) { return [[NSString alloc] initWithBytes:bytes length:length encoding:NSUTF8StringEncoding]; }
Class engineClass(void) { return Nil; }
bool isQuitting(void) { return false; }
void withProfile(NSString *name, void (^then)(ArdiaCoreProfile *)) { then([ArdiaCoreProfile new]); }
bool routeEvent(NSEvent *event, uint32_t stage) { return false; }
void closePicker(NSWindow *owner) {}
void askClosing(void (^answer)(BOOL leave)) { answer(true); }
void tellLink(ArdiaCoreTab *tab, NSDictionary *request) {}
void tellPasswordOffer(ArdiaCoreTab *tab, NSDictionary *prompt) {}
void checkPasswordOffer(BloodiaPage *page) {}
void forgetPasswordOffer(uint64_t page) {}
void *blood_mac_nswindow(uint64_t host) { return (__bridge void *)window; }
void *blood_mac_view(uint64_t host) { return (__bridge void *)canvas; }

static void run(double seconds) { [NSRunLoop.mainRunLoop runUntilDate:[NSDate dateWithTimeIntervalSinceNow:seconds]]; }

static ArdiaCoreTab *opened(uint64_t page) {
    bloodia_open_page(page, 1, NULL, 0, NULL, 0, 0, 0);
    [tabs.lastObject arriveAt:[NSString stringWithFormat:@"https://%llu.test/", page] title:@"Page"];
    return tabs.lastObject;
}
static void change(uint64_t from, uint64_t to) {
    bloodia_show(to);
    bloodia_hide(from);
}
static Notice arrival(NSUInteger at) {
    Notice notice;
    [arrivals[at] getValue:&notice size:sizeof notice];
    return notice;
}
static void openPopup(uint64_t view, uint64_t in, uint64_t page) {
    NSData *address = utf8(@"chrome-extension://a/p.html");
    bloodia_open_view(view, in, page, address.bytes, address.length, false);
}
static bool pressedAt(CGFloat x, CGFloat fromTop) {
    NSPoint at = [window.contentView convertPoint:NSMakePoint(x, NSHeight(window.contentView.bounds) - fromTop) toView:nil];
    return pressesView(windowNumbered(1), [NSEvent mouseEventWithType:NSEventTypeLeftMouseDown location:at modifierFlags:0 timestamp:0
        windowNumber:window.windowNumber context:nil eventNumber:0 clickCount:1 pressure:1]);
}

// An extension's popup over a window.
static void checkViews(BloodiaWindow *w) {
    NSView *content = canvas.superview;
    viewNews = [NSMutableArray array];

    // It opens out of sight and above all else, where the engine draws it, and tells its size.
    openPopup(1, 1, 2);
    NSView *room = popup.view.superview;
    assert(content.subviews.lastObject == room && room.clipsToBounds && !popup.view.hidden);
    assert([room.identifier isEqual:@UI_MAC_ABOVE_OVERLAY]);
    assert(!NSIntersectsRect(room.frame, content.bounds) && !pressedAt(10, 10));
    [popup.delegate tab:popup preferredSizeDidChange:NSMakeSize(120, 79.5)];
    assert([viewNews isEqual:@[ @"1 is 120x80" ]]);

    // It was given the keyboard before it could take it, so it gets it once more with its place, and only then. The engine's first
    // picture is not the page's, so it comes into sight a few frames later.
    bloodia_focus_view(1);
    bloodia_place_view(1, 20, 30, 120, 70);
    assert(!NSIntersectsRect(room.frame, content.bounds) && NSEqualSizes(room.frame.size, NSMakeSize(120, 70)));
    run(0.3);
    assert(NSEqualRects(room.frame, NSMakeRect(20, NSHeight(content.bounds) - 100, 120, 70)));

    bloodia_place_view(1, 20, 30, 120, 80);
    bloodia_place_view(1, 20, 30, 120, 90);
    assert(popup.focused == 2);
    assert(NSEqualRects(room.frame, NSMakeRect(20, NSHeight(content.bounds) - 120, 120, 90)) && NSEqualSizes(popup.view.frame.size, room.frame.size));

    // It stays where it is from the top left while the window changes, and only a press in it is one.
    [window setContentSize:NSMakeSize(260, 240)];
    assert(NSEqualRects(room.frame, NSMakeRect(20, 120, 120, 90)));
    [viewNews removeAllObjects];
    assert(pressedAt(21, 31) && pressedAt(139, 119) && !pressedAt(19, 31) && !pressedAt(21, 121) && !pressedAt(141, 60));
    assert(([viewNews isEqual:@[ @"1 pressed", @"1 pressed" ]]));

    // Bloodia closes it, and hears nothing more of it.
    [viewNews removeAllObjects];
    ArdiaCoreTab *first = popup;
    bloodia_close_view(1);
    assert(first.closed && !first.delegate && !room.window && !viewNews.count && !pressedAt(21, 31));
    for (int i = 0; i < 2; i++) bloodia_close_view(1);
    bloodia_place_view(1, 0, 0, 50, 50);
    bloodia_focus_view(1);
    assert(first.focused == 2);

    // It closes itself. All that the engine may still be calling lives until that call is over, and no longer.
    __weak id delegate, page, box;
    @autoreleasepool {
        openPopup(2, 1, 2);
        bloodia_place_view(2, 20, 30, 120, 80);
        delegate = popup.delegate;
        page = popup.view;
        box = popup.view.superview;
        [popup.delegate tabWillClose:popup];
        assert(!popup.closed && ![page window] && [viewNews isEqual:@[ @"2 closed" ]]);
        popup = nil;
        assert(delegate && page && box);
    }
    run(0.05);
    assert(!delegate && !page && !box);

    // One that does not open says so: no page, a page of another window, or an address the engine does not take.
    [viewNews removeAllObjects];
    openPopup(3, 1, 99);
    openPopup(4, 1, 20);
    bloodia_open_view(5, 1, 2, NULL, 0, false);
    assert(([viewNews isEqual:@[ @"3 failed", @"4 failed", @"5 failed" ]]) && !popup);

    // It goes with its window, and with the engine.
    [viewNews removeAllObjects];
    openPopup(6, 1, 2);
    ArdiaCoreTab *last = popup;
    closeViews(windowNumbered(2));
    assert(!last.closed);
    bloodia_close_window(1);
    assert(last.closed && !last.view.window && !viewNews.count);
    openPopup(7, 2, 20);
    last = popup;
    forgetViews();
    assert(!last.view.window && !last.delegate);
    run(0.05);
}

// An extension's side panel in a window whose page keeps the left half.
static void checkPanel(BloodiaWindow *w) {
    NSView *content = canvas.superview;
    viewNews = [NSMutableArray array];
    bloodia_page_color(0x101010);
    bloodia_place_pane(2, 0, 0, 100, 200);
    NSData *address = utf8(@"chrome-extension://a/panel.html");
    bloodia_open_view(10, 1, 2, address.bytes, address.length, true);
    bloodia_place_view(10, 100, 40, 100, 160);
    ArdiaCoreTab *tab = popup;
    NSView *room = tab.view.superview, *page = w.shown.tab.view;

    // It lies among the pages, below what Blood draws, and its ground is theirs.
    NSArray<NSView *> *order = content.subviews;
    assert([order indexOfObject:room] + 1 == [order indexOfObject:canvas] && [order indexOfObject:page] < [order indexOfObject:room]);
    assert(NSEqualRects(room.frame, NSMakeRect(100, NSHeight(content.bounds) - 200, 100, 160)) && tab.contentsBackgroundColor == pageGround());
    bloodia_page_color(0x202020);
    assert(tab.contentsBackgroundColor == pageGround());

    // Blood paints its place until the page is there, and hears of that once. A keyboard it was given before comes then.
    bloodia_focus_view(10);
    run(0.2);
    assert(!viewNews.count && tab.focused == 1);
    for (int i = 0; i < 2; i++) [tab.delegate tabDidCommitDocument:tab];
    run(0.3);
    assert([viewNews isEqual:@[ @"10 is 0x0" ]] && tab.focused == 2);

    // Points and presses in it are its own, but for those that something of ours covers.
    NSPoint in = NSMakePoint(150, NSHeight(content.bounds) - 100), beside = NSMakePoint(50, in.y);
    [viewNews removeAllObjects];
    assert([[content hitTest:in] isDescendantOf:tab.view] && ![[content hitTest:beside] isDescendantOf:tab.view]);
    assert(pressedAt(150, 100) && !pressedAt(50, 100) && !pressedAt(150, 20));
    float menu[] = {140, 80, 40, 40};
    bloodia_cover(1, menu, 4);
    assert(!pressedAt(150, 100) && pressedAt(110, 100) && ![[content hitTest:in] isDescendantOf:tab.view]);
    bloodia_cover(1, NULL, 0);
    assert(([viewNews isEqual:@[ @"10 pressed", @"10 pressed" ]]));

    // Out of sight it takes nothing and stays as it is. Back, it lies over a page that still holds the screen.
    for (int i = 0; i < 2; i++) bloodia_hide_view(10);
    assert(room.hidden && !tab.shownByHost && !tab.closed && tab.view.superview == room && !pressedAt(150, 100));
    [content addSubview:page positioned:NSWindowBelow relativeTo:canvas];
    bloodia_place_view(10, 90, 40, 110, 160);
    assert(!room.hidden && tab.shownByHost && NSWidth(room.frame) == 110 && [content.subviews indexOfObject:page] < [content.subviews indexOfObject:room]);

    // Where it gets larger than it has drawn, it has the window's color.
    CALayer *back = tab.view.subviews.firstObject.layer;
    back.backgroundColor = NSColor.whiteColor.CGColor;
    bloodia_place_view(10, 80, 40, 120, 160);
    assert(CGColorEqualToColor(back.backgroundColor, pageGround().CGColor));

    // The keyboard went to the page, to a field of ours or to another extension's popup. Nothing gives it back to a panel whose
    // page comes late, and the popup still gets it once more with its place.
    for (int to = 0; to < 3; to++) {
        bloodia_open_view(11, 1, 2, address.bytes, address.length, true);
        ArdiaCoreTab *late = popup;
        bloodia_focus_view(11);
        [late.delegate tabDidCommitDocument:late];
        if (to == 0) bloodia_focus(2);
        if (to == 1) bloodia_focus_window(1);
        if (to == 2) {
            openPopup(13, 1, 2);
            bloodia_focus_view(13);
            bloodia_place_view(13, 20, 30, 50, 50);
        }
        run(0.3);
        assert(late.focused == 1 && (to < 2 || popup.focused == 2));
        for (uint64_t view = 11; view < 14; view += 2) bloodia_close_view(view);
    }

    // A popup over it takes the presses there.
    [viewNews removeAllObjects];
    openPopup(12, 1, 2);
    bloodia_place_view(12, 120, 60, 50, 50);
    assert((pressedAt(150, 100) && pressedAt(110, 150) && [viewNews isEqual:@[ @"12 pressed", @"10 pressed" ]]));
    for (uint64_t view = 10; view < 13; view++) bloodia_close_view(view);
    assert(tab.closed && !room.window);
    bloodia_place_pane(2, 0, 0, 0, 0);
    run(0.05);
}

static id kept(BloodiaPage *page) { return [page valueForKey:@"oldPicture"]; }

int main(void) {
    @autoreleasepool {
        [NSApplication sharedApplication];
        tabs = [NSMutableArray array];
        told = [NSMutableArray array];
        arrivals = [NSMutableArray array];
        window = [[TestWindow alloc] initWithContentRect:NSMakeRect(0, 0, 200, 200) styleMask:NSWindowStyleMaskTitled backing:NSBackingStoreBuffered defer:NO];
        window.releasedWhenClosed = NO;
        canvas = [[TestCanvas alloc] initWithFrame:window.contentView.bounds];
        canvas.autoresizingMask = NSViewWidthSizable | NSViewHeightSizable;
        [window.contentView addSubview:canvas];
        [window orderFront:nil];
        assert(bloodia_open_window(1, 1));
        bloodia_place(1, 0, 0, 100, 100);
        BloodiaWindow *w = windowNumbered(1);
        ArdiaCoreTab *one = opened(1), *two = opened(2), *three = opened(3);
        bloodia_show(1);
        BloodiaPage *first = w.shown;
        // Nobody held the screen, so there was nothing to wait for.
        assert(!w.held.count && !first.waiting && !kept(first));

        // A page waits under the old one until it has drawn. Then neither the page nor the picture is kept.
        change(1, 2);
        assert([w.held isEqual:@[ first ]] && w.shown.waiting && kept(w.shown));
        [two draw];
        run(0.2);
        assert(!w.held.count && !kept(w.shown));

        // Two changes before the first page drew: none of the three keeps a picture for good.
        BloodiaPage *second = w.shown;
        change(2, 1);
        change(1, 3);
        assert(w.held.count == 2 && kept(w.shown));
        // A page that never draws has half a second.
        run(0.8);
        assert(!w.held.count && !kept(first) && !kept(second) && !kept(w.shown));

        // A closed page holds the screen, and goes at once when nobody can see it.
        change(3, 1);
        bloodia_close_page(3);
        assert(w.held.count && !three.closed);
        [window becomeUnseen:true];
        assert(!w.held.count && three.closed && !kept(w.shown));
        // Out of sight there are no frames to wait for.
        change(1, 2);
        assert(!w.held.count && !kept(w.shown));
        bloodia_close_page(1);
        assert(one.closed);

        // Each address gets its name, also when it is the last one's.
        [told removeAllObjects];
        [two arriveAt:@"https://2.test/again" title:@"Page"];
        run(0.05);
        assert(([told isEqual:@[ @"https://2.test/again", @"Page" ]]));

        // A window the engine asks for stays unseen until one of Blood's has taken its place, with every page in it.
        ArdiaCoreWindow *made = askedWindow();
        assert(made.window.alphaValue == 0 && made.window.ignoresMouseEvents);
        made.holds = @[ [ArdiaCoreTab new], [ArdiaCoreTab new] ];
        for (ArdiaCoreTab *tab in made.holds) [[BloodiaTabs shared] window:made didInsertTab:tab opener:nil disposition:@"foreground_tab"];
        run(0.05);
        assert(arrivals.count == 1 && arrival(0).window == 0);
        assert(bloodia_open_window(1, 2));
        ArdiaCoreWindow *old = windowNumbered(2).owner;
        bloodia_open_page(20, 2, NULL, 0, NULL, 0, 0, arrival(0).value);
        run(0.05);
        assert(windowNumbered(2).owner == made && old.closed && !made.closed);
        assert(arrivals.count == 2 && arrival(1).window == 2);

        // One whose page nobody takes goes with it. A page of a window of ours goes to that window.
        ArdiaCoreWindow *lost = askedWindow();
        ArdiaCoreTab *page = [ArdiaCoreTab new];
        [[BloodiaTabs shared] window:lost didInsertTab:page opener:nil disposition:@"foreground_tab"];
        [[BloodiaTabs shared] window:lost didRemoveTab:page];
        [[BloodiaTabs shared] window:made didInsertTab:[ArdiaCoreTab new] opener:nil disposition:@"background_tab"];
        run(0.05);
        assert(lost.closed && arrivals.count == 3 && arrival(2).window == 2 && arrival(2).flags == 1);

        // When the first page of a window that waits closes, the next one asks for the window. The last one closes it.
        ArdiaCoreWindow *left = askedWindow();
        NSArray<ArdiaCoreTab *> *group = @[ [ArdiaCoreTab new], [ArdiaCoreTab new], [ArdiaCoreTab new] ];
        for (ArdiaCoreTab *tab in group) [[BloodiaTabs shared] window:left didInsertTab:tab opener:nil disposition:@"foreground_tab"];
        run(0.05);
        assert(arrivals.count == 4);
        [[BloodiaTabs shared] window:left didRemoveTab:group[0]];
        run(0.05);
        assert(!left.closed && arrivals.count == 5 && arrival(4).window == 0 && arrival(4).value == arrival(3).value + 1);
        [[BloodiaTabs shared] window:left didRemoveTab:group[2]];
        run(0.05);
        assert(!left.closed && arrivals.count == 5);
        [[BloodiaTabs shared] window:left didRemoveTab:group[1]];
        run(0.05);
        assert(left.closed && arrivals.count == 5);

        // Until then nothing but the bridge may hold the window. It is still whole when Blood's takes it over.
        __weak ArdiaCoreWindow *only;
        ArdiaCoreTab *lone = [ArdiaCoreTab new];
        @autoreleasepool {
            only = askedWindow();
            [[BloodiaTabs shared] window:only didInsertTab:lone opener:nil disposition:@"foreground_tab"];
        }
        run(0.05);
        ArdiaCoreWindow *taken = takeAsked(lone);
        assert(taken && taken == only && taken.window);

        // The engine hears once when the person comes and once when they go, and a window that takes over hears it too.
        TestEngineDelegate *before = [TestEngineDelegate new], *after = [TestEngineDelegate new];
        ArdiaCoreWindow *fresh = unseenOwner(NSMakeRect(0, 0, 100, 100));
        w.owner.window.delegate = before;
        fresh.window.delegate = after;
        for (int i = 0; i < 2; i++) bloodia_window_active(1, true);
        assert([before.heard isEqual:@"+"]);
        [w changeOwner:fresh];
        assert([after.heard isEqual:@"+"]);
        for (int i = 0; i < 2; i++) bloodia_window_active(1, false);
        assert([after.heard isEqual:@"+-"] && [before.heard isEqual:@"+"]);
        bloodia_window_active(99, true);

        // The engine makes a page's layer white when the page names no color. Before it gets a new size, it has the window's.
        bloodia_page_color(0x070709);
        CALayer *back = two.view.subviews.firstObject.layer;
        void (^dark)(void) = ^{
            const CGFloat *c = CGColorGetComponents(back.backgroundColor);
            assert(back.backgroundColor && c[0] < 0.04 && c[2] < 0.04);
            back.backgroundColor = NSColor.whiteColor.CGColor;
        };
        back.backgroundColor = NSColor.whiteColor.CGColor;
        bloodia_place(1, 0, 0, 150, 150);
        dark();
        bloodia_place_pane(2, 10, 0, 80, 100);
        dark();
        [window setContentSize:NSMakeSize(260, 240)];
        dark();
        // A new page has no color at all yet.
        back.backgroundColor = NSColor.clearColor.CGColor;
        bloodia_place(1, 0, 0, 160, 150);
        dark();
        // It follows the window's color, and a color the page chose stays.
        bloodia_place(1, 0, 0, 160, 150);
        bloodia_page_color(0xe3dcd4);
        bloodia_place(1, 0, 0, 150, 150);
        assert(CGColorGetComponents(back.backgroundColor)[0] > 0.8);
        back.backgroundColor = NSColor.blueColor.CGColor;
        bloodia_place(1, 0, 0, 160, 150);
        assert(CGColorEqualToColor(back.backgroundColor, NSColor.blueColor.CGColor));

        // For a right-click menu the page's view names the engine's window, once and in the same turn.
        assert(two.view.window == window);
        assert(![w.shown respondsToSelector:NSSelectorFromString(@"tab:shareFromContextMenu:")]);
        assert(two.view.window == w.owner.window && two.view.window == window);
        assert(![w.shown respondsToSelector:NSSelectorFromString(@"tab:shareFromContextMenu:")]);
        run(0.05);
        assert(two.view.window == window);
        checkPanel(w);
        checkViews(w);
        [window orderOut:nil];
    }
    return 0;
}
