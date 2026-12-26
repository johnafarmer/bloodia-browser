// The pages' and windows' own rules over a stand-in for the engine. Build as a separate executable with pages.m and
// windows.m. It opens one window for a second.
#include "bridge.h"
#include <assert.h>

void bloodia_open_page(uint64_t, uint64_t, const uint8_t *, size_t, const uint8_t *, size_t, uint64_t, uint64_t);
void bloodia_show(uint64_t);
void bloodia_hide(uint64_t);
void bloodia_close_page(uint64_t);
bool bloodia_open_window(uint64_t, uint64_t);
void bloodia_place(uint64_t, float, float, float, float);
void bloodia_window_active(uint64_t, bool);

@interface NSObject (BloodiaPage)
- (void)tabDidChangeURL:(id)tab;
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
- (void)noteShownByHost:(BOOL)shown {}
- (void)closeNow { self.closed = true; }
@end

static NSMutableArray<ArdiaCoreTab *> *tabs;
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
@end
#pragma clang diagnostic pop

// What pages.m and windows.m need of the rest of the bridge.
static NSMutableArray<NSString *> *told;
static TestWindow *window;
static NSView *canvas;
static NSMutableArray<NSValue *> *arrivals;
void tell(Notice notice, NSData *text) {
    if (notice.kind == NoticeArrived) [arrivals addObject:[NSValue valueWithBytes:&notice objCType:@encode(Notice)]];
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
static id kept(BloodiaPage *page) { return [page valueForKey:@"oldPicture"]; }

int main(void) {
    @autoreleasepool {
        [NSApplication sharedApplication];
        tabs = [NSMutableArray array];
        told = [NSMutableArray array];
        arrivals = [NSMutableArray array];
        window = [[TestWindow alloc] initWithContentRect:NSMakeRect(0, 0, 200, 200) styleMask:NSWindowStyleMaskTitled backing:NSBackingStoreBuffered defer:NO];
        window.releasedWhenClosed = NO;
        canvas = [[NSView alloc] initWithFrame:window.contentView.bounds];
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

        // For a right-click menu the page's view names the engine's window, once and in the same turn.
        assert(two.view.window == window);
        assert(![w.shown respondsToSelector:NSSelectorFromString(@"tab:shareFromContextMenu:")]);
        assert(two.view.window == w.owner.window && two.view.window == window);
        assert(![w.shown respondsToSelector:NSSelectorFromString(@"tab:shareFromContextMenu:")]);
        run(0.05);
        assert(two.view.window == window);
        [window orderOut:nil];
    }
    return 0;
}
