// The bridge's part about extensions over a stand-in for the engine. Build as a separate executable with extensions.m and
// downloads.m.
#include "bridge.h"
#include <assert.h>

void bloodia_answer_extension(const uint8_t *, size_t, bool);
void bloodia_ask_extension(uint64_t, uint64_t, uint32_t, const uint8_t *, size_t);

@interface NSObject (Engine)
- (void)engine:(id)sender extensionInstallPrompt:(NSDictionary *)prompt profile:(id)profile tab:(id)tab;
- (BOOL)engine:(id)sender extensionActionPopup:(NSDictionary *)popup tab:(id)tab;
- (BOOL)engine:(id)sender extensionActionShortcut:(NSDictionary *)shortcut tab:(id)tab;
- (void)engine:(id)sender extensionSidePanel:(NSDictionary *)panel tab:(id)tab;
@end

@interface ArdiaCoreProfile ()
@property(readwrite) NSString *path;
@property(readwrite) BOOL offTheRecord;
@end
@interface ArdiaCoreTab ()
@property(readwrite, weak) ArdiaCoreProfile *profile;
@end
@interface BloodiaPage ()
@property(readwrite) uint64_t ident;
@property(readwrite) BloodiaWindow *window;
@property(readwrite) ArdiaCoreTab *tab;
@end
@interface BloodiaWindow ()
@property(readwrite) uint64_t ident;
@end

static NSMutableArray<NSString *> *answers;
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wincomplete-implementation"
@implementation ArdiaCoreProfile
@end
@implementation ArdiaCoreEngine
+ (void)resolveExtensionInstallPrompt:(NSString *)request accepted:(BOOL)accepted {
    [answers addObject:[NSString stringWithFormat:@"%@ %d", request, accepted]];
}
@end
@implementation ArdiaCoreTab
- (NSDictionary *)actionStatesForExtensions:(NSArray *)extensions {
    return @{extensions.firstObject : @{@"title" : @"One\ntwo", @"badgeColor" : NSNull.null, @"enabled" : @YES}};
}
- (NSString *)executeExtensionAction:(NSString *)extension { return @"popup"; }
- (NSString *)sidePanelURLForExtension:(NSString *)extension { return nil; }
@end
@implementation BloodiaWindow
@end
@implementation BloodiaPage
@end
@implementation BloodiaDelegate
@end
#pragma clang diagnostic pop

// What the two files need of the rest of the bridge.
static NSMutableArray<NSString *> *told;
static Notice last;
static BloodiaPage *page;
static void (*news)(void *, const char *, const char *);
static void hearWith(void (*sink)(void *, const char *, const char *), void *context) { news = sink; }
void tell(Notice notice, NSData *text) {
    last = notice;
    [told addObject:[NSString stringWithFormat:@"%u %@", notice.kind, [[NSString alloc] initWithData:text ?: [NSData data] encoding:NSUTF8StringEncoding]]];
}
NSData *utf8(NSString *text) { return [text dataUsingEncoding:NSUTF8StringEncoding]; }
NSString *text(const uint8_t *bytes, size_t length) { return [[NSString alloc] initWithBytes:bytes length:length encoding:NSUTF8StringEncoding]; }
Class engineClass(void) { return ArdiaCoreEngine.class; }
void *engineSymbol(const char *name) { return hearWith; }
void withProfile(NSString *name, void (^then)(ArdiaCoreProfile *)) {}
void callService(const char *name, ArdiaCoreProfile *profile, NSDictionary *args, void (^done)(NSDictionary *)) {}
BloodiaPage *pageNumbered(uint64_t ident) { return ident && ident == page.ident ? page : nil; }
uint64_t pageNumber(ArdiaCoreTab *tab) { return tab && tab == page.tab ? page.ident : 0; }

static void run(void) { [NSRunLoop.mainRunLoop runUntilDate:[NSDate dateWithTimeIntervalSinceNow:0.02]]; }
static NSString *ask(uint64_t of, uint32_t what, NSString *args) {
    NSData *words = utf8(args);
    bloodia_ask_extension(9, of, what, words.bytes, words.length);
    assert(last.kind == NoticeServed && last.value == 9);
    return [told.lastObject substringFromIndex:3];
}

int main(void) {
    @autoreleasepool {
        answers = [NSMutableArray array];
        told = [NSMutableArray array];
        ArdiaCoreProfile *profile = [ArdiaCoreProfile new], *hidden = [ArdiaCoreProfile new];
        profile.path = hidden.path = @"/x/Profile p01";
        hidden.offTheRecord = YES;
        page = [BloodiaPage new];
        page.ident = 7;
        page.window = [BloodiaWindow new];
        page.window.ident = 3;
        page.tab = [ArdiaCoreTab new];
        page.tab.profile = profile;
        ArdiaCoreTab *stranger = [ArdiaCoreTab new];
        BloodiaDelegate *delegate = [BloodiaDelegate new];

        // A question goes to Blood with everything in it, and the bridge gives no answer of its own.
        NSDictionary *prompt = @{@"requestId" : @"install1", @"name" : @"A\nb\u202E", @"type" : @"install"};
        [delegate engine:nil extensionInstallPrompt:prompt profile:profile tab:page.tab];
        NSArray<NSString *> *lines = [told.lastObject componentsSeparatedByString:@"\n"];
        assert(last.kind == NoticeExtensionAsked && last.page == 7 && lines.count == 3);
        assert([lines[0] isEqual:@"41 install1"] && [lines[1] isEqual:@"Profile p01"]);
        assert([[NSJSONSerialization JSONObjectWithData:utf8(lines[2]) options:0 error:nil] isEqual:prompt]);
        // One without a profile of Bloodia's names none.
        for (ArdiaCoreProfile *each in @[ hidden, NSNull.null ]) {
            [delegate engine:nil extensionInstallPrompt:prompt profile:(id)each == NSNull.null ? nil : each tab:nil];
            assert(last.page == 0 && [told.lastObject hasPrefix:@"41 install1\n?\n"]);
        }
        run();
        assert(!answers.count);

        // One that can not be passed on gets its no, once.
        [told removeAllObjects];
        [delegate engine:nil extensionInstallPrompt:@{@"requestId" : @"install2", @"icon" : [NSDate date]} profile:profile tab:nil];
        run();
        assert(!told.count && [answers isEqual:@[ @"install2 0" ]]);

        // Blood's answers pass as they are.
        bloodia_answer_extension((const uint8_t *)"install1", 8, false);
        bloodia_answer_extension((const uint8_t *)"install3", 8, true);
        assert(([answers isEqual:@[ @"install2 0", @"install1 0", @"install3 1" ]]));

        // What is asked about a page always has an answer, also when the page is gone.
        assert(([ask(7, ExtensionButtons, @"[\"abc\"]") containsString:@"\"title\":\"One\\ntwo\""]));
        assert([ask(7, ExtensionButtons, @"no list") isEqual:@""]);
        assert([ask(7, ExtensionPress, @"abc") isEqual:@"\"popup\""]);
        assert([ask(7, ExtensionPanel, @"abc") isEqual:@""]);
        for (uint32_t what = 0; what < 4; what++) assert([ask(8, what, @"[\"abc\"]") isEqual:@""]);

        // Keys and a popup are for a page of ours. The engine hears no about any other.
        assert([delegate engine:nil extensionActionShortcut:@{@"extensionId" : @"abc"} tab:page.tab]);
        assert(last.window == 3 && [told.lastObject isEqual:@"42 Profile p01\nabc"]);
        assert([delegate engine:nil extensionActionPopup:@{@"extensionId" : @"abc"} tab:page.tab]);
        assert(last.page == 7 && [told.lastObject isEqual:@"43 abc"]);
        for (NSNumber *open in @[ @YES, @NO ]) {
            [delegate engine:nil extensionSidePanel:@{@"extensionId" : @"abc", @"open" : open} tab:page.tab];
            assert(last.page == 7 && last.flags == open.boolValue && [told.lastObject isEqual:@"49 abc"]);
        }
        NSUInteger count = told.count;
        assert(![delegate engine:nil extensionActionShortcut:@{@"extensionId" : @"abc"} tab:stranger]);
        assert(![delegate engine:nil extensionActionPopup:@{@"extensionId" : @"abc"} tab:stranger]);
        page.tab.profile = hidden;
        assert(![delegate engine:nil extensionActionShortcut:@{@"extensionId" : @"abc"} tab:page.tab]);
        assert(told.count == count);

        // Of the engine's news only what Blood reads wakes it.
        watchDownloads(profile);
        news(NULL, "extensions.changed", "{\"profile\":\"\"}");
        assert([told.lastObject isEqual:@"40 {\"topic\":\"extensions.changed\",\"payload\":{\"profile\":\"\"}}"]);
        news(NULL, "downloads.changed", "{}");
        assert([told.lastObject isEqual:@"25 {\"topic\":\"downloads.changed\",\"payload\":{}}"]);
        count = told.count;
        news(NULL, "extensions.grants", "{}");
        news(NULL, "extensionInstalled", "{}");
        assert(told.count == count);
    }
    return 0;
}
