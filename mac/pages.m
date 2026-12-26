#include "bridge.h"

static NSMutableDictionary<NSNumber *, BloodiaPage *> *pages;
// Pages that were closed and are still running their last scripts, with the window that owns them.
static NSMapTable<ArdiaCoreTab *, BloodiaWindow *> *leaving;
// Pages the engine made because another page asked, until Blood takes or refuses them.
static NSMutableDictionary<NSNumber *, ArdiaCoreTab *> *offers;
static uint64_t lastOffer;
// Set while the engine makes a page because Blood asked.
static bool opening;
static NSColor *pageColor;

@interface BloodiaPage ()
// What the person sees in place of a page that crashed. On macOS the engine leaves the place empty.
@property NSView *notice;
@property bool changed;
@property bool failed;
// Blood closed it, and it still holds the screen for the next page.
@property bool closing;
// What the engine last drew before the page left the screen. Its owner is gone by the time the page is back.
@property id oldPicture;
// What Blood was last told.
@property NSString *toldURL, *toldTitle, *toldIcon;
@property bool toldFailed, toldLoading, toldSound;
@property uint32_t toldCanGo, toldProgress;
// A load began or ended since the last report. One that did both, such as a file, is told as an end.
@property bool loadingChanged;
- (instancetype)initWithIdent:(uint64_t)ident window:(BloodiaWindow *)window;
- (void)take:(ArdiaCoreTab *)tab;
- (void)show;
- (void)comeForward;
- (void)report;
@end

static BloodiaPage *numbered(uint64_t page) { return pages[@(page)]; }
BloodiaPage *pageNumbered(uint64_t ident) { return numbered(ident); }

static BloodiaPage *pageOf(ArdiaCoreTab *tab) {
    for (BloodiaPage *page in pages.objectEnumerator) if (tab && page.tab == tab) return page;
    return nil;
}

// The colors are the page background and secondary text of look/README.md.
static NSView *crashNotice(NSRect frame) {
    NSBox *box = [[NSBox alloc] initWithFrame:frame];
    box.boxType = NSBoxCustom;
    box.borderWidth = 0;
    box.fillColor = [NSColor colorWithSRGBRed:7 / 255.0 green:7 / 255.0 blue:9 / 255.0 alpha:1];
    box.autoresizingMask = NSViewWidthSizable | NSViewHeightSizable;
    NSTextField *label = [NSTextField labelWithString:@"This page stopped working. Reload it to try again."];
    label.textColor = [NSColor colorWithSRGBRed:156 / 255.0 green:141 / 255.0 blue:136 / 255.0 alpha:1];
    label.font = [NSFont systemFontOfSize:15];
    label.translatesAutoresizingMaskIntoConstraints = NO;
    [box.contentView addSubview:label];
    [label.centerXAnchor constraintEqualToAnchor:box.contentView.centerXAnchor].active = YES;
    [label.centerYAnchor constraintEqualToAnchor:box.contentView.centerYAnchor].active = YES;
    return box;
}

@implementation BloodiaPage
- (instancetype)initWithIdent:(uint64_t)ident window:(BloodiaWindow *)window {
    if (!(self = [super init])) return nil;
    _ident = ident;
    _window = window;
    _toldURL = _toldTitle = _toldIcon = @"";
    return self;
}

- (void)take:(ArdiaCoreTab *)tab {
    _tab = tab;
    tab.delegate = self;
    tab.contentsBackgroundColor = pageColor;
    // A page in the background is laid out at the size it will be shown in.
    tab.view.frame = self.frame;
    tell((Notice){.kind = NoticeOpened, .page = _ident}, nil);
    [self tabDidChangeSecurity:tab];
    [self tabDidChangeZoom:tab];
    [self note];
}

- (NSRect)frame { return [_window frameOf:_place]; }

// The engine asks this for every right-click menu, right before it opens it.
- (BOOL)respondsToSelector:(SEL)method {
    if (method == NSSelectorFromString(@"tab:shareFromContextMenu:")) nameOwner(_tab.view, _window.owner.window);
    return [super respondsToSelector:method];
}

- (void)setPlace:(NSRect)place {
    _place = place;
    _tab.view.frame = self.frame;
    if (_window.shown == self) _window.shown = self;
}

- (void)show {
    NSView *view = _tab.view;
    if (!view) return;
    [self comeForward];
    view.frame = self.frame;
    view.autoresizingMask = NSViewWidthSizable | NSViewHeightSizable;
    // The engine hides the view of a page made in the background.
    view.hidden = NO;
    NSArray<BloodiaPage *> *there = [_window.pages arrayByAddingObjectsFromArray:_window.held];
    // A loaded page goes under those it may replace until the engine has drawn it again. Any other goes over them at once.
    // A window nobody sees gets no frames, so nothing there would end the wait.
    self.waiting = there.count && ![there containsObject:self] && self.committed.length && !_notice && _window.visible;
    if (_waiting) _oldPicture = self.picture;
    NSView *above = _window.canvas;
    if (_waiting) {
        NSArray<NSView *> *views = [there valueForKeyPath:@"tab.view"];
        for (NSView *each in _window.canvas.superview.subviews) if ([views containsObject:each]) { above = each; break; }
    }
    [_window.canvas.superview addSubview:view positioned:NSWindowBelow relativeTo:above];
    [_window.held removeObject:self];
    if (![_window.pages containsObject:self]) [_window.pages addObject:self];
    [_window letGo];
    [_tab noteInShownSlot];
    [_tab noteShownByHost:YES];
}

// The engine's window has one active tab, whose dialogs it brings up. It is the one the person is in.
- (void)comeForward {
    _window.owner.activeProfile = _tab.profile;
    [_window.owner activateTab:_tab];
    _window.shown = self;
}

- (void)hide {
    if (![_window.pages containsObject:self]) return;
    [_window.pages removeObject:self];
    if (_window.shown == self) _window.shown = _window.pages.lastObject;
    for (BloodiaPage *page in _window.pages) if (page.waiting) return [_window hold:self];
    [self leave];
    [_window letGo];
}

- (void)leave {
    self.waiting = false;
    [_tab noteShownByHost:NO];
    [_tab.view removeFromSuperview];
    if (_closing) [_tab closeNow];
}

- (void)checkDrawn {
    id picture = _waiting ? self.picture : nil;
    if (!picture || picture == _oldPicture) return;
    self.waiting = false;
}

- (void)setWaiting:(bool)waiting {
    _waiting = waiting;
    // It can be a whole screen of memory.
    if (!waiting) _oldPicture = nil;
}

// The engine keeps the page's picture two layers below the view that draws it, and puts a new one there when it draws again.
- (id)picture {
    for (NSView *view in _tab.view.subviews) {
        if (![NSClassFromString(@"ArdiaCorePageView") isPageView:view]) continue;
        for (CALayer *tree in view.layer.sublayers) {
            CALayer *layer = tree.sublayers.lastObject;
            if (layer) return layer.contents ?: layer;
        }
    }
    return nil;
}

// The engine calls these in the middle of its own work, several for one change. Blood hears the outcome afterwards.
- (void)note {
    if (_changed) return;
    _changed = true;
    dispatch_async(dispatch_get_main_queue(), ^{ drain(); });
}

- (NSString *)committed {
    for (NSDictionary *entry in _tab.navigationEntries) {
        if ([entry[@"committed"] boolValue]) return entry[@"url"] ?: @"";
    }
    return @"";
}

- (void)report {
    if (!_changed) return;
    _changed = false;
    checkPasswordOffer(self);
    NSString *url = self.committed, *title = _tab.title ?: @"", *icon = _tab.faviconURL ?: @"";
    if (url.length && !_notice && (![url isEqualToString:_toldURL] || _failed != _toldFailed)) {
        _toldURL = url;
        _toldFailed = _failed;
        // History names each address, and this one may have the title of the last.
        _toldTitle = @"";
        tell((Notice){.kind = NoticeCommitted, .page = _ident, .flags = _failed}, utf8(url));
    }
    if (![title isEqualToString:_toldTitle]) {
        _toldTitle = title;
        tell((Notice){.kind = NoticeTitled, .page = _ident}, utf8(title));
    }
    if (![icon isEqualToString:_toldIcon]) {
        _toldIcon = icon;
        tell((Notice){.kind = NoticeIcon, .page = _ident}, utf8(icon));
    }
    uint32_t canGo = (_tab.canGoBack ? 1 : 0) | (_tab.canGoForward ? 2 : 0);
    if (canGo != _toldCanGo) {
        _toldCanGo = canGo;
        tell((Notice){.kind = NoticeCanGo, .page = _ident, .flags = canGo}, nil);
    }
    if (_tab.loading != _toldLoading || (_loadingChanged && !_tab.loading)) {
        _toldLoading = _tab.loading;
        _toldProgress = 0;
        tell((Notice){.kind = NoticeLoading, .page = _ident, .flags = _toldLoading}, nil);
    }
    _loadingChanged = false;
    uint32_t progress = _toldLoading ? (uint32_t)(MIN(MAX(_tab.progress, 0), 1) * 100) : 0;
    if (progress != _toldProgress) {
        _toldProgress = progress;
        tell((Notice){.kind = NoticeProgress, .page = _ident, .flags = progress}, nil);
    }
    if (_tab.audible != _toldSound) {
        _toldSound = _tab.audible;
        tell((Notice){.kind = NoticeSound, .page = _ident, .flags = _toldSound}, nil);
    }
}

- (void)tabDidChangeTitle:(id)tab { [self note]; }
- (void)tabDidChangeURL:(id)tab { [self note]; }
- (void)tabDidChangeLoading:(id)tab {
    _loadingChanged = true;
    [self note];
}
- (void)tabDidChangeProgress:(id)tab { [self note]; }
- (void)tabDidChangeFavicon:(id)tab { [self note]; }
- (void)tabDidChangeNavigationState:(id)tab { [self note]; }
- (void)tabDidChangeAudio:(id)tab { [self note]; }
- (void)tabDidChangeSecurity:(ArdiaCoreTab *)tab {
    NSDictionary *info = tab.securityInfo;
    NSString *level = info[@"level"];
    NSUInteger flags = [@[@"secure", @"mixed", @"insecure", @"certificateError"] indexOfObject:level ?: @""];
    NSDictionary *cert = info[@"certificate"], *issuer = [cert isKindOfClass:NSDictionary.class] ? cert[@"issuer"] : nil;
    if (![issuer isKindOfClass:NSDictionary.class]) issuer = nil;
    NSString *name = [issuer[@"organizations"] firstObject] ?: issuer[@"displayName"];
    tell((Notice){.kind = NoticeLinked, .page = _ident, .flags = flags == NSNotFound ? 0 : (uint32_t)flags + 1},
         utf8([NSString stringWithFormat:@"%@\n%@", info[@"url"] ?: @"", name ?: @""]));
}
- (void)tabDidChangeZoom:(ArdiaCoreTab *)tab { tell((Notice){.kind = NoticeZoomed, .page = _ident, .flags = (uint32_t)lround(tab.zoomFactor * 100)}, nil); }

// For a page that will not load the engine commits its own error page first, and then says why.
- (void)tabDidCommitDocument:(id)tab {
    _failed = false;
    [_notice removeFromSuperview];
    _notice = nil;
    [self note];
}
- (void)tab:(ArdiaCoreTab *)tab didFailLoad:(NSString *)url code:(int)code description:(NSString *)text {
    _failed = [url isEqualToString:self.committed];
    [self note];
}
// A page in the background has a question for the person.
- (void)tab:(id)tab requestsActivation:(NSString *)reason { tell((Notice){.kind = NoticeWanted, .page = _ident}, nil); }
- (void)tab:(id)tab rendererGone:(NSString *)status code:(int)code {
    [_notice removeFromSuperview];
    _notice = crashNotice(_tab.view.bounds);
    [_tab.view addSubview:_notice];
    // Loading it again counts as arriving, even at the same address.
    _toldURL = @"";
    tell((Notice){.kind = NoticeCrashed, .page = _ident}, nil);
}

// Bloodia has no screen for this yet, so it gets the answer a person who declines would give. A file chooser is not here:
// without an answer from us the engine brings up the system's own panel.
- (void)tab:(id)tab externalAppRequest:(NSDictionary *)request {
    tellLink(tab, request);
}
@end

// A page that waits, and that no page of ours opened.
static void tellArrival(uint64_t offer, uint64_t window, bool background) {
    ArdiaCoreTab *tab = offers[@(offer)];
    if (!tab) return;
    NSString *text = [NSString stringWithFormat:@"%@\n%@", tab.profile.path.lastPathComponent, tab.url];
    tell((Notice){.kind = NoticeArrived, .window = window, .value = offer, .flags = background}, utf8(text));
}

@implementation BloodiaTabs
+ (instancetype)shared {
    static BloodiaTabs *shared;
    if (!shared) shared = [BloodiaTabs new];
    return shared;
}

- (void)window:(ArdiaCoreWindow *)owner didInsertTab:(ArdiaCoreTab *)tab opener:(ArdiaCoreTab *)opener disposition:(NSString *)how {
    if (opening) return;
    // Bloodia has no private windows, so a private page comes from nowhere.
    bool known = !tab.profile.offTheRecord, alone = wasAsked(owner);
    BloodiaPage *from = known && !alone ? pageOf(opener) : nil;
    BloodiaWindow *home = from ? from.window : windowOwning(owner);
    // An extension's page has no opener, but the engine made it for one of our windows or asked for one.
    bool arrives = known && !from && (home || alone);
    if (!offers) offers = [NSMutableDictionary dictionary];
    offers[@(++lastOffer)] = tab;
    bool background = [how isEqualToString:@"background_tab"];
    uint64_t offer = lastOffer;
    // The window's first page brings the others along, once it has one of Blood's.
    if (alone && !isFirstIn(owner, tab) && known) return;
    // The engine gives the page its address once this call returns.
    dispatch_async(dispatch_get_main_queue(), ^{
        if (arrives) return tellArrival(offer, home.ident, background);
        if (!offers[@(offer)]) return;
        tell((Notice){.kind = NoticeOffer, .page = from.ident, .window = home.ident, .value = offer, .flags = background}, utf8(tab.url));
    });
}

- (void)window:(id)owner didRemoveTab:(ArdiaCoreTab *)tab {
    BloodiaPage *page = pageOf(tab);
    if (page) {
        if (isQuitting()) tell((Notice){.kind = NoticeQuitting}, nil);
        [page hide];
        // Nothing of it is left to hold.
        if ([page.window.held containsObject:page]) {
            [page.window.held removeObject:page];
            [page leave];
        }
        forgetPasswordOffer(page.ident);
        [pages removeObjectForKey:@(page.ident)];
        tell((Notice){.kind = NoticeClosed, .page = page.ident}, nil);
    }
    [offers removeObjectsForKeys:[offers allKeysForObject:tab]];
    BloodiaWindow *window = [leaving objectForKey:tab];
    [leaving removeObjectForKey:tab];
    [window closeWhenEmpty];
    // The next page speaks for the window now. A private one was refused by itself.
    ArdiaCoreTab *next = leaveAsked(owner, tab);
    if (!next || next.profile.offTheRecord) return;
    NSArray<NSNumber *> *waiting = [offers allKeysForObject:next];
    dispatch_async(dispatch_get_main_queue(), ^{
        for (NSNumber *offer in waiting) tellArrival(offer.unsignedLongLongValue, 0, false);
    });
}

// A key the page saw and left alone. Command with an arrow moves the cursor in a page's text field, which the page does
// not count as using the key.
- (BOOL)window:(ArdiaCoreWindow *)owner handleKeyEvent:(NSEvent *)event {
    BloodiaWindow *window = windowOwning(owner);
    if (event.type != NSEventTypeKeyDown || !window) return NO;
    unichar key = event.charactersIgnoringModifiers.length ? [event.charactersIgnoringModifiers characterAtIndex:0] : 0;
    bool arrow = key == NSLeftArrowFunctionKey || key == NSRightArrowFunctionKey;
    if (arrow && [NSClassFromString(@"ArdiaCorePageView") isEditingText:(NSView *)window.window.firstResponder]) return YES;
    if (!routeEvent(event, KeyLeftOver)) return NO;
    dispatch_async(dispatch_get_main_queue(), ^{ drain(); });
    return YES;
}

- (void)window:(id)owner tab:(ArdiaCoreTab *)tab didChangeFullscreen:(BOOL)on {
    tell((Notice){.kind = NoticePageFilled, .page = pageOf(tab).ident, .flags = on}, nil);
}
- (void)window:(id)owner passwordPrompt:(NSDictionary *)prompt forTab:(ArdiaCoreTab *)tab { tellPasswordOffer(tab, prompt); }
- (void)window:(id)owner autofillPrompt:(NSDictionary *)prompt forTab:(ArdiaCoreTab *)tab {
    dispatch_async(dispatch_get_main_queue(), ^{ [tab resolveAutofillPrompt:[prompt[@"id"] integerValue] action:@"dismiss"]; });
}
- (void)window:(id)owner confirmCloseWithDownloads:(int)count completion:(void (^)(BOOL))completion { askClosing(completion); }
@end

uint64_t pageNumber(ArdiaCoreTab *tab) { return pageOf(tab).ident; }

void tellRefused(ArdiaCoreTab *tab) {
    tell((Notice){.kind = NoticeRefused, .page = pageOf(tab).ident}, nil);
}

bool windowHasPages(BloodiaWindow *window) {
    for (ArdiaCoreTab *tab in leaving) if ([leaving objectForKey:tab] == window) return true;
    return false;
}

void reportPages(void) { for (BloodiaPage *page in pages.allValues) [page report]; }

void forgetPages(void) {
    pages = nil;
    offers = nil;
    leaving = nil;
    forgetAsked();
}

// `adopt` is an offer's number, or 0. `like` is a page whose back and forward list to copy, or 0.
void bloodia_open_page(uint64_t ident, uint64_t window, const uint8_t *profile, size_t profileLength,
                       const uint8_t *url, size_t urlLength, uint64_t like, uint64_t adopt) {
    BloodiaPage *page = [[BloodiaPage alloc] initWithIdent:ident window:windowNumbered(window)];
    NSString *address = text(url, urlLength);
    if (!pages) pages = [NSMutableDictionary dictionary];
    pages[@(ident)] = page;
    ArdiaCoreTab *offered = offers[@(adopt)];
    [offers removeObjectForKey:@(adopt)];
    if (offered) {
        ArdiaCoreWindow *made = takeAsked(offered);
        if (made) {
            [page.window changeOwner:made];
            for (ArdiaCoreTab *tab in [made tabsForProfile:offered.profile]) {
                for (NSNumber *offer in [offers allKeysForObject:tab]) tellArrival(offer.unsignedLongLongValue, window, true);
            }
        } else [page.window.owner adoptTab:offered];
        [page take:offered];
        // It became a file before Blood had it, and nobody heard of that.
        if (!offered.loading && offered.url.length && !page.committed.length) tell((Notice){.kind = NoticeBecameFile, .page = ident}, nil);
        return;
    }
    withProfile(text(profile, profileLength), ^(ArdiaCoreProfile *found) {
        // It may have been closed while its profile was loading.
        if (numbered(ident) != page) return;
        ArdiaCoreWindow *owner = page.window.owner;
        ArdiaCoreTab *source = numbered(like).tab, *tab;
        opening = true;
        // An offer that is gone was a page that closed itself at once.
        if (found && !adopt) {
            if (source.profile == found) tab = [owner duplicateTab:source profile:found foreground:NO];
            [tab loadIfNeeded];
            if (!tab) tab = [owner openTab:address profile:found foreground:NO];
        }
        opening = false;
        if (tab) return [page take:tab];
        forgetPasswordOffer(ident);
        [pages removeObjectForKey:@(ident)];
        tell((Notice){.kind = NoticeNotOpened, .page = ident}, nil);
    });
}

void bloodia_load(uint64_t page, const uint8_t *url, size_t length) {
    [numbered(page).tab loadURL:text(url, length) userInitiated:YES];
}

// What lies behind every page, until its first frame.
void bloodia_page_color(uint32_t rgb) {
    static uint32_t given;
    if (pageColor && rgb == given) return;
    given = rgb;
    pageColor = [NSColor colorWithSRGBRed:(rgb >> 16) / 255.0 green:(rgb >> 8 & 255) / 255.0 blue:(rgb & 255) / 255.0 alpha:1];
    for (BloodiaPage *page in pages.objectEnumerator) page.tab.contentsBackgroundColor = pageColor;
}

void bloodia_leave_full_screen(uint64_t page) { [numbered(page).tab exitFullscreen]; }
void bloodia_zoom(uint64_t page, uint32_t percent) { numbered(page).tab.zoomFactor = percent / 100.0; }
void bloodia_mute(uint64_t page, bool muted) { numbered(page).tab.muted = muted; }
void bloodia_show(uint64_t page) { [numbered(page) show]; }
void bloodia_hide(uint64_t page) { [numbered(page) hide]; }
void bloodia_back(uint64_t page) { [numbered(page).tab goBack]; }
void bloodia_forward(uint64_t page) { [numbered(page).tab goForward]; }
void bloodia_stop(uint64_t page) { [numbered(page).tab stop]; }
void bloodia_reload(uint64_t page, bool fresh) {
    if (fresh) [numbered(page).tab reloadIgnoringCache];
    else [numbered(page).tab reload];
}

// An empty box gives the page the window's place.
void bloodia_place_pane(uint64_t page, float x, float y, float width, float height) {
    numbered(page).place = NSMakeRect(x, y, width, height);
}

void bloodia_focus(uint64_t page) {
    if (numbered(page).window.shown != numbered(page)) [numbered(page) comeForward];
    [numbered(page).tab focus];
    // Update the active text input client before AppKit delivers another key.
    [NSApp updateWindows];
}

// Closes without asking. Nothing more is told about the page.
void bloodia_close_page(uint64_t ident) {
    BloodiaPage *page = numbered(ident);
    [page hide];
    forgetPasswordOffer(ident);
    [pages removeObjectForKey:@(ident)];
    ArdiaCoreTab *tab = page.tab;
    tab.delegate = nil;
    if (!leaving) leaving = [NSMapTable strongToStrongObjectsMapTable];
    if (tab) [leaving setObject:page.window forKey:tab];
    if ([page.window.held containsObject:page]) page.closing = true;
    else [tab closeNow];
}

void closePages(BloodiaWindow *window) {
    for (BloodiaPage *page in pages.allValues) if (page.window == window) bloodia_close_page(page.ident);
}

// A page that wants to keep unsaved work asks the person, who may stay. Then nothing is told.
void bloodia_ask_to_close(uint64_t ident) {
    [numbered(ident).tab askBeforeLeaving:^(BOOL leave) {
        if (!leave || !numbered(ident)) return;
        tell((Notice){.kind = NoticeClosed, .page = ident}, nil);
        // Blood hears of it first and shows the next page, so that this one can hold the screen for it.
        dispatch_async(dispatch_get_main_queue(), ^{ bloodia_close_page(ident); });
    }];
}

void bloodia_refuse(uint64_t offer) {
    ArdiaCoreTab *tab = offers[@(offer)];
    [offers removeObjectForKey:@(offer)];
    [tab closeNow];
}
