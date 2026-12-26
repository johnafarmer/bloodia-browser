#include "bridge.h"
#include <crt_externs.h>
#include <dlfcn.h>
#include <fcntl.h>
#include <signal.h>
#include <unistd.h>

typedef bool (*Prepare)(void);
typedef uint64_t (*Step)(uint64_t state, bool stopping);
typedef bool (*Key)(uint64_t state, uint64_t window, uint32_t character, uint32_t mods, uint32_t stage);
typedef bool (*Header)(uint64_t state, uint64_t window);

static void *library;
static Class engine;
static Prepare prepare;
static Step step;
static Key key;
static Header header;
static uint64_t state;
static bool failed;

Class engineClass(void) { return engine; }
void *engineSymbol(const char *name) { return dlsym(library, name); }

bool isQuitting(void) { return [[[engine sharedEngine] keepAliveState] hasSuffix:@"trying_to_quit=1"]; }

// Notices wait here, so Blood never runs inside one of the engine's calls.
static NSMutableArray<NSDictionary *> *notices;
static bool waking;

NSData *utf8(NSString *text) { return [text dataUsingEncoding:NSUTF8StringEncoding allowLossyConversion:YES]; }

NSString *text(const uint8_t *bytes, size_t length) {
    return [[NSString alloc] initWithBytes:bytes length:length encoding:NSUTF8StringEncoding] ?: @"";
}

void tell(Notice notice, NSData *text) {
    if (!notices) notices = [NSMutableArray array];
    notice.length = text.length;
    [notices addObject:@{@"notice" : [NSData dataWithBytes:&notice length:sizeof notice], @"text" : text ?: [NSData data]}];
    if (waking) return;
    waking = true;
    dispatch_async(dispatch_get_main_queue(), ^{
        waking = false;
        drain();
    });
}

bool bloodia_next(Notice *notice) {
    if (!notices.count) reportPages();
    if (!notices.count) return false;
    [notices[0][@"notice"] getBytes:notice length:sizeof *notice];
    return true;
}

// Takes the notice `bloodia_next` named, with its text.
void bloodia_take(uint8_t *into, size_t size) {
    NSData *text = notices[0][@"text"];
    [text getBytes:into length:MIN(size, text.length)];
    [notices removeObjectAtIndex:0];
}

void drain(void) { if (state) step(state, false); }

bool takesKey(BloodiaWindow *window, uint32_t character, uint32_t mods, uint32_t stage) {
    return state && window && key(state, window.ident, character, mods, stage);
}

bool headerIsFree(BloodiaWindow *window) { return state && header(state, window.ident); }

// The engine first asks pages that want to keep unsaved work. It may cancel, and then nothing has changed.
void bloodia_quit(void) {
    dispatch_async(dispatch_get_main_queue(), ^{ [[engine sharedEngine] quit]; });
}

// The engine refuses a page's permission requests by itself. Without a folder it uses the ones of an installed Ardia.
// `tools/run` names a throwaway one.
static const char **withSettings(NSString *root, int *argc, const char **argv) {
    const char *own[5] = {"--deny-permission-prompts"};
    int count = 1;
    if (!getenv("ARDIA_DATA_DIR")) {
        setenv("ARDIA_DATA_DIR", root.fileSystemRepresentation, 1);
        NSString *data = [@"--user-data-dir=" stringByAppendingString:[root stringByAppendingPathComponent:@"Chromium"]];
        own[count++] = strdup(data.fileSystemRepresentation);
        own[count++] = "--profile-directory=Default";
        own[count++] = "--no-first-run";
        own[count++] = "--no-default-browser-check";
    }
    const char **all = calloc(*argc + count + 1, sizeof *all);
    memcpy(all, argv, *argc * sizeof *all);
    memcpy(all + *argc, own, count * sizeof *all);
    *argc += count;
    return all;
}

// Only for first starts. Another launch must not move the download rule while this one is still reading it.
// An interrupted launch releases the lock even if the engine never finished opening the profile.
static int starting = -1;

bool bloodia_hold_first(const uint8_t *folder, size_t length) {
    starting = open(text(folder, length).fileSystemRepresentation, O_RDONLY | O_DIRECTORY | O_CLOEXEC | O_EXLOCK | O_NONBLOCK);
    return starting >= 0;
}

// A killed first start leaves the engine's lock links dangling. Its new-profile check runs before it
// cleans them up and treats any dangling link as possible old data. Only remove links from a dead
// local process, with the folder held and the profile known to be empty. Never follow their targets.
static bool clearFirstLock(void) {
    char lock[PATH_MAX], host[MAXHOSTNAMELEN];
    ssize_t length = readlinkat(starting, "SingletonLock", lock, sizeof lock);
    if (length < 0) return errno == ENOENT;
    if (length == sizeof lock || gethostname(host, sizeof host)) return false;
    lock[length] = 0;
    char *pid = strrchr(lock, '-');
    if (!pid) return false;
    *pid++ = 0;
    if (strcmp(lock, host)) return false;
    char *end;
    long owner = strtol(pid, &end, 10);
    if (*end || owner <= 0 || owner > INT_MAX || kill((pid_t)owner, 0) == 0 || errno != ESRCH) return false;

    const char *names[] = {"SingletonSocket", "SingletonCookie", "SingletonLock"};
    for (size_t i = 0; i < 3; i++) {
        if (readlinkat(starting, names[i], lock, sizeof lock) < 0) {
            if (errno == ENOENT) continue;
            return false;
        }
        if (unlinkat(starting, names[i], 0)) return false;
    }
    return true;
}

@interface BloodiaDelegate : NSObject
@end

@implementation BloodiaDelegate
// The engine has checked for a new profile and taken its lock. It has yet to read any preferences.
// A nonzero answer ends startup and releases the lock.
- (int)engineDidAcquireProfileAtPath:(NSString *)path { return prepare && !prepare() ? 1 : 0; }

- (void)engineDidStart {
    if (starting >= 0) close(starting);
    dispatch_async(dispatch_get_main_queue(), ^{
        blood_mac_attach(drain);
        state = step(0, false);
        if (state) {
            installInput();
        } else {
            failed = true;
            [[engine sharedEngine] quit];
        }
    });
}

- (void)engineWillShutDown {
    removeInput();
    forgetLook();
    closePicker(nil);
    blood_mac_attach(NULL);
    uint64_t closing = state;
    state = 0;
    if (closing) step(closing, true);
    notices = nil;
    forgetPages();
    forgetWindows();
    forgetProfiles();
}

- (void)engineQuitCancelled { tell((Notice){.kind = NoticeQuitCancelled}, nil); }

// Nil refuses a window the engine wants for itself, such as an installed web app's.
- (id)engineWindowForNewBrowserOfProfile:(id)profile type:(NSString *)type { return nil; }

- (BOOL)engineIsReservedKeyEvent:(NSEvent *)event { return routeEvent(event, KeyAsked); }
- (BOOL)engineIsReservedKey:(NSString *)key unshiftedKey:(NSString *)plain modifiers:(NSEventModifierFlags)mods {
    return routeKey(windowFor(NSApp.keyWindow), plain.length ? plain : key, mods, KeyAsked);
}

// Bloodia has no screens for these yet. Each is refused once the engine's call has returned, so no page waits for an answer.
- (void)engine:(id)sender permissionRequest:(NSDictionary *)request tab:(id)tab {
    dispatch_async(dispatch_get_main_queue(), ^{ [engine resolvePermission:request[@"id"] result:@"deny" remember:NO]; });
}
- (void)engine:(id)sender permissionRequestDismissed:(NSString *)request {}
- (void)engine:(id)sender deviceChooser:(NSDictionary *)chooser tab:(id)tab {
    if (![chooser[@"open"] boolValue]) return;
    dispatch_async(dispatch_get_main_queue(), ^{ [engine cancelDeviceChooser:[chooser[@"id"] intValue]]; });
    tellRefused(tab, RefusedOther);
}
- (void)engine:(id)sender castDialog:(NSDictionary *)dialog tab:(id)tab {
    if (![dialog[@"open"] boolValue]) return;
    dispatch_async(dispatch_get_main_queue(), ^{ [engine closeCastDialog:[dialog[@"id"] intValue]]; });
    tellRefused(tab, RefusedOther);
}
- (void)engine:(id)sender castRoutes:(NSArray *)routes profile:(id)profile {}
- (void)engine:(id)sender extensionInstallPrompt:(NSDictionary *)prompt profile:(id)profile tab:(id)tab {
    dispatch_async(dispatch_get_main_queue(), ^{
        [engine resolveExtensionInstallPrompt:prompt[@"requestId"] accepted:NO];
    });
    tellRefused(tab, RefusedExtension);
}
- (void)engine:(id)sender extensionInstallFailed:(NSString *)message tab:(id)tab {}
- (void)engine:(id)sender extensionSidePanel:(NSDictionary *)panel tab:(id)tab {}
- (BOOL)engine:(id)sender extensionActionPopup:(NSDictionary *)popup tab:(id)tab { return NO; }
- (BOOL)engine:(id)sender extensionActionShortcut:(NSDictionary *)shortcut tab:(id)tab { return NO; }
@end

int bloodia_run(Step onStep, Key onKey, Header onHeader, Write onWrite, Prepare onPrepare,
                const uint8_t *root, size_t length) {
    @autoreleasepool {
        if (onPrepare && !clearFirstLock()) {
            fprintf(stderr, "bloodia: cannot take the new profile's lock\n");
            return 1;
        }
        NSString *path = [NSBundle.mainBundle.privateFrameworksPath
            stringByAppendingPathComponent:@"Chromium Framework.framework/Chromium Framework"];
        library = dlopen(path.fileSystemRepresentation, RTLD_NOW | RTLD_LOCAL);
        if (!library) {
            fprintf(stderr, "Bloodia: %s\n", dlerror());
            return 1;
        }
        engine = NSClassFromString(@"ArdiaCoreEngine");
        if (!engine) return 1;
        bool (*storage)(Class, NSString *, bool) = dlsym(RTLD_DEFAULT, "bloodiaStorage");
        if (!storage || !storage(engine, text(root, length), onPrepare != NULL)) {
            fprintf(stderr, "Bloodia: cannot set up Safe Storage, so Bloodia does not start\n");
            return 1;
        }
        prepare = onPrepare;
        step = onStep;
        key = onKey;
        header = onHeader;
        keepWith(onWrite);
        int argc = *_NSGetArgc();
        const char **argv = withSettings(text(root, length), &argc, (const char **)*_NSGetArgv());
        int result = [engine runWithArgc:argc argv:argv delegate:[BloodiaDelegate new]];
        return failed ? 1 : result;
    }
}
