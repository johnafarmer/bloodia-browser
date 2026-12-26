#pragma once
#import <AppKit/AppKit.h>
#import <QuartzCore/QuartzCore.h>

// Only the selectors used here from ArdiaCore.h at Ardia v0.2.53 (Apache-2.0, see NOTICE).
// The release ships the classes in Chromium Framework without headers.
@class ArdiaCoreTab;

@interface ArdiaCoreProfile : NSObject
- (NSString *)loadComponentExtension:(NSString *)path;
@property(readonly) NSString *path;
@property(readonly) BOOL offTheRecord;
@property BOOL passwordsOffered;
@property BOOL addressesAutofilled;
@property BOOL cardsAutofilled;
@end

@interface ArdiaCoreEngine : NSObject
+ (int)runWithArgc:(int)argc argv:(const char **)argv delegate:(id)delegate;
+ (instancetype)sharedEngine;
+ (void)resolvePermission:(NSString *)request result:(NSString *)result remember:(BOOL)remember;
+ (void)resolveExternalApp:(NSString *)request open:(BOOL)open remember:(BOOL)remember;
+ (void)cancelDeviceChooser:(int)chooser;
+ (void)closeCastDialog:(int)dialog;
+ (void)resolveExtensionInstallPrompt:(NSString *)request accepted:(BOOL)accepted;
- (void)loadProfile:(NSString *)folder completion:(void (^)(ArdiaCoreProfile *profile))completion;
- (void)quit;
@property(readonly) NSString *keepAliveState;
@end

@interface ArdiaCoreTab : NSObject
@property(weak) id delegate;
@property(readonly) NSView *view;
@property(readonly, weak) ArdiaCoreProfile *profile;
@property(readonly) NSString *url;
@property(readonly) NSString *title;
@property(readonly) NSString *faviconURL;
@property(readonly) NSArray<NSDictionary *> *navigationEntries;
@property(readonly) BOOL loading;
@property(readonly) double progress;
@property(readonly) BOOL canGoBack;
@property(readonly) BOOL canGoForward;
@property(readonly) BOOL audible;
@property(readonly) NSDictionary *securityInfo;
@property(nonatomic) double zoomFactor;
@property(nonatomic) BOOL muted;
// Behind the page while the engine has nothing of it to show.
@property(nonatomic) NSColor *contentsBackgroundColor;
- (void)loadURL:(NSString *)url userInitiated:(BOOL)userInitiated;
- (void)loadIfNeeded;
// `code` hands its answer as JSON to `post('result', json)`.
- (void)evaluate:(NSString *)code completion:(void (^)(NSString *json))completion;
- (void)goBack;
- (void)goForward;
- (void)reload;
- (void)reloadIgnoringCache;
- (void)stop;
- (void)focus;
- (void)find:(NSString *)text forward:(BOOL)forward;
- (void)stopFinding;
- (void)askBeforeLeaving:(void (^)(BOOL leave))answer;
- (void)closeNow;
- (void)noteInShownSlot;
- (void)noteShownByHost:(BOOL)shown;
- (void)exitFullscreen;
// What the engine offers to keep now, or nil. Never the password itself.
@property(readonly) NSDictionary *passwordPrompt;
- (void)resolvePasswordPrompt:(NSString *)action username:(NSString *)username password:(NSString *)password;
- (void)resolveAutofillPrompt:(NSInteger)prompt action:(NSString *)action;
- (NSDictionary<NSString *, NSDictionary *> *)actionStatesForExtensions:(NSArray<NSString *> *)extensions;
- (NSString *)executeExtensionAction:(NSString *)extension;
- (NSString *)sidePanelURLForExtension:(NSString *)extension;
@end

@interface ArdiaCorePageView : NSObject
+ (BOOL)isPageView:(NSView *)view;
+ (BOOL)isEditingText:(NSView *)view;
@end

@interface ArdiaCoreWindow : NSObject
@property(weak) id delegate;
@property(readonly) NSWindow *window;
@property(nonatomic) ArdiaCoreProfile *activeProfile;
@property(nonatomic) BOOL actedFullScreen;
- (instancetype)initWithContentRect:(NSRect)rect;
- (ArdiaCoreTab *)openTab:(NSString *)url profile:(ArdiaCoreProfile *)profile foreground:(BOOL)foreground;
- (ArdiaCoreTab *)duplicateTab:(ArdiaCoreTab *)source profile:(ArdiaCoreProfile *)profile foreground:(BOOL)foreground;
- (NSInteger)adoptTab:(ArdiaCoreTab *)tab;
- (NSArray<ArdiaCoreTab *> *)tabsForProfile:(ArdiaCoreProfile *)profile;
- (void)activateTab:(ArdiaCoreTab *)tab;
// A page of an extension that is no tab, or nil. It closes with `closeNow`.
- (ArdiaCoreTab *)openExtensionView:(NSString *)url profile:(ArdiaCoreProfile *)profile kind:(NSString *)kind;
- (void)showInactive;
- (void)close;
@end
