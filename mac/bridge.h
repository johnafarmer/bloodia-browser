#pragma once
#import "engine.h"
#include "../pkg/ui/mac/ui_abi.h"

// What the engine and the windows tell Blood. `mac/notice.blood` has the same numbers.
enum {
    NoticeCommitted = 1,   // text: address, flags: 1 when it is the engine's error page
    NoticeTitled = 2,      // text
    NoticeIcon = 3,        // text: address
    NoticeLoading = 4,     // flags: 1 while loading
    NoticeCanGo = 5,       // flags: 1 back, 2 forward
    NoticeSound = 6,       // flags: 1 while playing
    NoticeNotOpened = 7,
    NoticeClosed = 8,      // the page closed itself, or the engine closed it
    NoticeCrashed = 9,
    NoticeOffer = 10,      // page: the opener or 0, value: the offer, flags: 1 for background, text: address
    NoticeIconFile = 11,   // value: the caller's number, text: the icon as PNG, empty when the engine has none
    NoticeWanted = 12,
    NoticePressed = 13,
    NoticeQuitting = 14,
    NoticeQuitCancelled = 15,
    NoticeOpened = 16,
    NoticeBlurred = 17,    // the keyboard went to another program
    NoticeRefused = 18,    // page or 0
    NoticeLook = 19,       // flags: 1 light, 2 less motion
    NoticeQuitAsked = 20,  // the app menu's Quit
    NoticeProgress = 21,   // flags: how much of the page has come, in percent
    NoticePageFilled = 22, // flags: 1 while the page wants the whole screen
    NoticeFilled = 23,     // window, flags: 1 while it fills the whole screen
    NoticeFound = 24,      // value: how many places the search found, flags: which one the page stands on, from 1,
                           // window: 1 when the search is over
    NoticePower = 29,      // flags: 1 while the Mac is in low power mode
    NoticeFilePicked = 30, // flags: 1 with a file, text: its path, value: 1 when a folder was asked for
    NoticeWorked = 31,     // value: the box of work that is done
    NoticeExtended = 45,   // value: the profile's number
    NoticeDownloads = 25,  // text: the engine's words about downloads, as `{"topic", "payload"}`
    NoticeFileMissing = 26, // value: the download whose file is not there
    NoticeClosingAsked = 27, // value: the number of the question, for `bloodia_answer_closing`
    NoticeArrived = 39,    // window or 0 for a new one, value: the offer, flags: 1 for background, text: the profile's folder and, on a line of
                           // its own, the address
    NoticeBecameFile = 28, // what the page went to is a download now
    NoticeAsked = 36,      // page or 0, text: the question as JSON, which `mac/asks.blood` reads
    NoticeOffered = 37,    // page, value: the offer's number, text: the offer as JSON, which `mac/passwords.blood` reads
    NoticeOfferGone = 38,  // page, value: the offer's number
    NoticeAskGone = 32,    // text: the question's id
    NoticeLinked = 34,     // flags: 0 not known, 1 secure, 2 mixed, 3 open, 4 a certificate the engine does not trust, text: the address it is about and, on a line of its own, who signed
    NoticeZoomed = 35,     // flags: percent
    NoticeExtensionNews = 40,  // text: the engine's words about extensions, as `{"topic", "payload"}`
    NoticeExtensionAsked = 41, // page or 0, text: the engine's name for the question, the profile's folder and the question as
                               // JSON, each on a line of its own
    NoticeExtensionKey = 42,   // window, text: the profile's folder and, on a line of its own, the extension
    NoticeExtensionPopup = 43, // page, text: the extension that wants its popup open
    NoticeViewSized = 46,      // value: the view, flags: how wide it wants to be times 65536, and how high. Of a side panel it comes
                               // once, when its page is there
    NoticeViewPressed = 47,    // value: the view
    NoticeViewClosed = 48,     // value: the view, which closed itself, flags: 1 when it did not open
    NoticePanelAsked = 49,     // page, flags: 1 to open and 0 to close, text: the extension whose side panel it is
    NoticeServed = 33,     // value: the caller's number, text: the service's reply, empty when it could not be asked
};

// What `bloodia_ask_extension` asks about a page.
enum { ExtensionButtons, ExtensionPress, ExtensionPanel };

// When a key is asked about: before the page sees it, or after the page left it alone.
enum { KeyAsked, KeyPressedFirst, KeyLeftOver };

typedef struct {
    uint32_t kind;
    uint32_t flags;
    uint64_t page;
    uint64_t window;
    uint64_t value;
    uint64_t length;
} Notice;

// Queues a notice and wakes Blood after the engine's call has returned.
void tell(Notice notice, NSData *text);
NSData *utf8(NSString *text);
NSString *text(const uint8_t *bytes, size_t length);

// Says what Bloodia turned down, so that the person hears of it.
void tellRefused(ArdiaCoreTab *tab);

// Asks one of the engine's services about a profile. The reply is nil without that service.
void callService(const char *name, ArdiaCoreProfile *profile, NSDictionary *args, void (^done)(NSDictionary *reply));
// Has the engine tell of the profile's downloads from now on, and of those there are.
void watchDownloads(ArdiaCoreProfile *profile);
// Asks the person whether to end the app although files are coming in.
void askClosing(void (^answer)(BOOL leave));
enum { FileCheck, FileOpen, FileShow };
// Pass a page's question on. Blood answers each one.
void tellPermission(ArdiaCoreTab *tab, NSDictionary *request);
void tellLink(ArdiaCoreTab *tab, NSDictionary *request);
void tellAskGone(NSString *ask);

// Runs Blood now: events, what they ask of the engine, a frame.
void drain(void);

// What the engine calls. The part about extensions is in extensions.m.
@interface BloodiaDelegate : NSObject
@end

@class BloodiaPage;

// One Blood window, and the engine's window that owns its pages and is never seen.
@interface BloodiaWindow : NSObject
@property(readonly) uint64_t ident;
@property(readonly) NSWindow *window;
@property(readonly) NSView *canvas;
@property(readonly) ArdiaCoreWindow *owner;
// The page the person is in, or was shown last.
@property(nonatomic, weak) BloodiaPage *shown;
// The pages Blood shows: one, or two side by side.
@property(readonly) NSMutableArray<BloodiaPage *> *pages;
// Pages that were shown before, still on the screen over new ones that the engine has no frame for yet.
@property(readonly) NSMutableArray<BloodiaPage *> *held;
// A box of Blood's as AppKit counts, from the bottom.
- (NSRect)frameOf:(NSRect)area;
// Keeps the page on the screen until every new one is drawn.
- (void)hold:(BloodiaPage *)page;
// Whether the person can see any of it.
@property(readonly) bool visible;
// Takes the held pages away, unless a new one still waits for its frame.
- (void)letGo;
- (void)letGoNow;
// Whether something of ours lies over the pages here.
- (bool)covers:(NSPoint)point;
// The page that takes this point, if none of ours covers it.
- (BloodiaPage *)pageAt:(NSPoint)point;
- (bool)headerHas:(NSPoint)point;
- (void)closeWhenEmpty;
// Whether the engine takes its unseen window for the one the person is in. It would never see that by itself.
@property(nonatomic) bool active;
// Puts this one, with the pages in it, in the place of the owner it has, which must have none.
- (void)changeOwner:(ArdiaCoreWindow *)owner;
@end

BloodiaWindow *windowFor(NSWindow *window);
BloodiaWindow *windowOwning(ArdiaCoreWindow *owner);
BloodiaWindow *windowNumbered(uint64_t ident);
void forgetWindows(void);

@interface BloodiaPage : NSObject
@property(readonly) uint64_t ident;
@property(readonly) BloodiaWindow *window;
@property(readonly) ArdiaCoreTab *tab;
// Where the page goes in its window.
@property(readonly) NSRect frame;
// Its own place as Blood counts, or empty when it has the window's.
@property(nonatomic) NSRect place;
// It lies under the held pages until the engine has drawn it.
@property(nonatomic) bool waiting;
- (void)checkDrawn;
// Makes it the engine's active page.
- (void)comeForward;
// Before the page gets larger.
- (void)layGround;
// Takes the page off the screen.
- (void)leave;
@end

BloodiaPage *pageNumbered(uint64_t ident);
// The window's color, which lies behind every page until its first frame. The two after it give it to those that are open.
NSColor *pageGround(void);
void colorPages(void);
void colorViews(void);
// The layer of the view that draws the page.
CALayer *pageLayer(ArdiaCoreTab *tab);
// Before a page gets larger: what it has not drawn yet has the window's color, unless the page chose one. `laid` is what the
// last call for this page returned.
id layGround(ArdiaCoreTab *tab, id laid);

// An offer of the engine to keep a password. `check` tells Blood when it no longer stands.
void tellPasswordOffer(ArdiaCoreTab *tab, NSDictionary *prompt);
void checkPasswordOffer(BloodiaPage *page);
void forgetPasswordOffer(uint64_t page);
// Copies no password any more, and takes the one Bloodia copied off the clipboard unless something else is there by now.
void forgetCopies(void);

// The delegate of every engine window.
@interface BloodiaTabs : NSObject
+ (instancetype)shared;
@end

// A window of the engine's that is never seen.
ArdiaCoreWindow *unseenOwner(NSRect frame);
// One for a page that asks for a window. It waits for a window of Blood's, which its first page asks for.
ArdiaCoreWindow *askedWindow(void);
bool wasAsked(ArdiaCoreWindow *owner);
// Whether this is the first page of a window that waits. Later ones wait for the window with it.
bool isFirstIn(ArdiaCoreWindow *owner, ArdiaCoreTab *tab);
// The window that waits for this page, which waits no longer.
ArdiaCoreWindow *takeAsked(ArdiaCoreTab *tab);
// Takes a page that is gone out of a window that waits. Returns the page that is the first one in its place, if there is a
// new one. A window with no page left closes.
ArdiaCoreTab *leaveAsked(ArdiaCoreWindow *owner, ArdiaCoreTab *tab);
void forgetAsked(void);

// Takes the extensions' pages over this window away.
void closeViews(BloodiaWindow *window);
// Whether this press is in one of them, which Blood then hears.
bool pressesView(BloodiaWindow *window, NSEvent *event);
// The view of the side panel that takes this point, as Blood counts, if nothing of ours covers it.
NSView *panelAt(BloodiaWindow *window, NSPoint point);
// Something else gets the keyboard: a page, a field of ours or another view. No view may take it back for itself.
void leaveViews(void);
// The window gets another size.
void groundViews(BloodiaWindow *window);
void forgetViews(void);

// Has the page's view name the engine's window when it is next asked for its window, in this turn.
void nameOwner(NSView *view, NSWindow *owner);

// Whether pages this window owned are still on their way out.
bool windowHasPages(BloodiaWindow *window);
void closePages(BloodiaWindow *window);
void reportPages(void);
// 0 when Blood does not have the page.
uint64_t pageNumber(ArdiaCoreTab *tab);
void forgetPages(void);

Class engineClass(void);
void *engineSymbol(const char *name);
// One of the engine's services, `ac_*`. Both texts are JSON, and the reply is only there during its call.
typedef void (*Reply)(void *context, const char *json);
typedef void (*Service)(const char *profile, const char *args, Reply reply, void *context);
// Whether the engine is ending the app, whoever asked.
bool isQuitting(void);
// Calls back with nil when the profile cannot be used.
void withProfile(NSString *name, void (^then)(ArdiaCoreProfile *profile));
void forgetProfiles(void);
void forgetExtensions(void);

// Asks Blood whether a key is one of its own. Past `KeyAsked` it is also acted on in the next turn.
bool takesKey(BloodiaWindow *window, uint32_t character, uint32_t mods, uint32_t stage);
// Whether nothing in the window's header is under the pointer.
bool headerIsFree(BloodiaWindow *window);
// Runs a box of Blood's writes and returns a box of those that failed, or 0. It is called on the writing thread.
typedef uint64_t (*Write)(uint64_t writes);
void keepWith(Write write);

bool routeKey(BloodiaWindow *window, NSString *plain, NSEventModifierFlags flags, uint32_t stage);
bool routeEvent(NSEvent *event, uint32_t stage);
void forgetLook(void);
// Calls off the file picker on this window, or on any.
void closePicker(NSWindow *window);
void installInput(void);
void removeInput(void);
