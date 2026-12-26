#include "bridge.h"

// Extensions that come with Bloodia: loading one in a profile, and the page of its own that says when it works. See
// `BuiltIn` in app/built_in.blood.

// More than enough for as long as pages wait. After that only this page is given up, not the extension.
enum { MostTries = 2000 };

@interface BuiltIn : NSObject
@property uint64_t number;
@property NSString *url, *ready;
@property ArdiaCoreProfile *profile;
// A window that is never shown. The engine lets go of a profile when its last page closes, and of the extension with it.
@property ArdiaCoreWindow *owner;
@property ArdiaCoreTab *tab;
@property int tries;
@end

@implementation BuiltIn
- (void)answer { tell((Notice){.kind = NoticeExtended, .value = _number}, nil); }

- (void)close {
    [_tab closeNow];
    [_owner close];
    _tab = nil;
    _owner = nil;
}

- (void)open {
    ArdiaCoreTab *before = _tab;
    _tab = [_owner openTab:_url profile:_profile foreground:NO];
    [before closeNow];
    if (_tab) [self ask];
    else [self answer];
}

- (void)ask {
    ArdiaCoreTab *asked = _tab;
    if (_tries++ >= MostTries) return [self answer];
    // An answer comes for each question, also when the page goes away.
    [asked evaluate:_ready completion:^(NSString *json) {
        if (self.tab != asked) return;
        if ([json isEqualToString:@"\"ready\""]) return [self answer];
        bool useless = [json isEqualToString:@"\"again\""];
        dispatch_after(dispatch_time(DISPATCH_TIME_NOW, 10 * NSEC_PER_MSEC), dispatch_get_main_queue(), ^{
            if (self.tab != asked) return;
            if (useless) [self open];
            else [self ask];
        });
    }];
}
@end

static NSMutableDictionary<NSNumber *, BuiltIn *> *builtIns;
// Counts for each profile what was asked, so that an older question gives way to a newer one.
static NSMutableDictionary<NSNumber *, NSNumber *> *asks;

static NSString *folder(NSString *name) {
    return [[NSBundle.mainBundle.resourcePath stringByAppendingPathComponent:@"Extensions"] stringByAppendingPathComponent:name];
}

bool bloodia_has_extension(const uint8_t *name, size_t length) {
    return [NSFileManager.defaultManager fileExistsAtPath:[folder(text(name, length)) stringByAppendingPathComponent:@"manifest.json"]];
}

// `number` is the profile's, and comes back with the answer.
void bloodia_extend(uint64_t number, const uint8_t *profile, size_t profileLength, const uint8_t *name, size_t nameLength,
                    const uint8_t *page, size_t pageLength, const uint8_t *ready, size_t readyLength, bool on) {
    NSString *extension = text(name, nameLength), *path = text(page, pageLength), *code = text(ready, readyLength);
    if (!builtIns) {
        builtIns = [NSMutableDictionary dictionary];
        asks = [NSMutableDictionary dictionary];
    }
    NSNumber *key = @(number), *ask = @(asks[key].intValue + 1);
    asks[key] = ask;
    BuiltIn *before = builtIns[key];
    [builtIns removeObjectForKey:key];
    withProfile(text(profile, profileLength), ^(ArdiaCoreProfile *found) {
        if (![asks[key] isEqual:ask]) return [before close];
        NSString *ident = [found loadComponentExtension:folder(on ? extension : [extension stringByAppendingString:@"-off"])];
        // Its page goes last. Until then it holds on to the profile.
        [before close];
        if (!ident.length) fprintf(stderr, "bloodia: could not load %s, so pages open without it\n", extension.UTF8String);
        if (!on) return;
        BuiltIn *it = [BuiltIn new];
        it.number = number;
        if (!ident.length) return [it answer];
        it.url = [NSString stringWithFormat:@"chrome-extension://%@/%@", ident, path];
        it.ready = code;
        it.profile = found;
        it.owner = unseenOwner(NSMakeRect(0, 0, 400, 300));
        // Its page is not one of Bloodia's.
        it.owner.delegate = nil;
        builtIns[key] = it;
        [it open];
    });
}

void forgetExtensions(void) {
    builtIns = nil;
    asks = nil;
}
