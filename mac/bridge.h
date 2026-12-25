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
    NoticeRefused = 18,    // page or 0, value: a `Refusal`
    NoticeLook = 19,       // flags: 1 light, 2 less motion
    NoticeQuitAsked = 20,  // the app menu's Quit
};

// The order of `app.Wish`.
enum { RefusedDownload, RefusedFullScreen, RefusedExtension, RefusedOther };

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
void tellRefused(ArdiaCoreTab *tab, uint64_t wish);

// Runs Blood now: events, what they ask of the engine, a frame.
void drain(void);

@class BloodiaPage;

// One Blood window, and the engine's window that owns its pages and is never seen.
@interface BloodiaWindow : NSObject
@property(readonly) uint64_t ident;
@property(readonly) NSWindow *window;
@property(readonly) NSView *canvas;
@property(readonly) ArdiaCoreWindow *owner;
@property(readonly) NSRect pageFrame;
@property(weak) BloodiaPage *shown;
// The page that was shown before, still on the screen over `shown` while the engine has no frame for that one.
@property(nonatomic) BloodiaPage *held;
- (void)letGo;
- (bool)pageTakes:(NSPoint)point;
- (bool)headerHas:(NSPoint)point;
- (void)closeWhenEmpty;
@end

BloodiaWindow *windowFor(NSWindow *window);
BloodiaWindow *windowOwning(ArdiaCoreWindow *owner);
BloodiaWindow *windowNumbered(uint64_t ident);
void forgetWindows(void);

@interface BloodiaPage : NSObject
@property(readonly) uint64_t ident;
@property(readonly) BloodiaWindow *window;
@property(readonly) ArdiaCoreTab *tab;
// Whether the engine has drawn the page since it was shown.
@property(readonly) bool drawn;
// Takes the page off the screen.
- (void)leave;
@end

// The delegate of every engine window.
@interface BloodiaTabs : NSObject
+ (instancetype)shared;
@end

// Whether pages this window owned are still on their way out.
bool windowHasPages(BloodiaWindow *window);
void closePages(BloodiaWindow *window);
void reportPages(void);
void forgetPages(void);

Class engineClass(void);
void *engineSymbol(const char *name);
// Whether the engine is ending the app, whoever asked.
bool isQuitting(void);
// Calls back with nil when the profile cannot be used.
void withProfile(NSString *name, void (^then)(ArdiaCoreProfile *profile));
void forgetProfiles(void);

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
void installInput(void);
void removeInput(void);
