#include "bridge.h"

static NSMutableDictionary<NSString *, ArdiaCoreProfile *> *profiles;
static NSMutableDictionary<NSString *, NSMutableArray *> *waiting;

typedef void (*Reply)(void *context, const char *json);
typedef void (*Service)(const char *profile, const char *args, Reply reply, void *context);

static void answer(void *context, const char *json) {
    void (^done)(NSDictionary *) = CFBridgingRelease(context);
    done([NSJSONSerialization JSONObjectWithData:[NSData dataWithBytes:json length:strlen(json)] options:0 error:nil]);
}

void callService(const char *name, ArdiaCoreProfile *profile, NSDictionary *args, void (^done)(NSDictionary *reply)) {
    Service service = (Service)engineSymbol(name);
    if (!service) return done(nil);
    NSData *json = [NSJSONSerialization dataWithJSONObject:args options:0 error:nil];
    service(profile.path.UTF8String, text(json.bytes, json.length).UTF8String, answer, (void *)CFBridgingRetain([done copy]));
}

static void prepare(ArdiaCoreProfile *profile) {
    // The engine would offer to keep these, and Bloodia has no screen to answer on.
    profile.passwordsOffered = NO;
    profile.addressesAutofilled = NO;
    profile.cardsAutofilled = NO;
    watchDownloads(profile);
}

// The engine keeps the default profile in the folder `Default` and any other in `Profile NAME`.
void withProfile(NSString *name, void (^then)(ArdiaCoreProfile *)) {
    ArdiaCoreProfile *known = profiles[name];
    if (known) return then(known);
    if (!waiting) waiting = [NSMutableDictionary dictionary];
    if (waiting[name]) return [waiting[name] addObject:[then copy]];
    waiting[name] = [NSMutableArray arrayWithObject:[then copy]];
    NSString *folder = name.length ? [@"Profile " stringByAppendingString:name] : @"Default";
    [[engineClass() sharedEngine] loadProfile:folder completion:^(ArdiaCoreProfile *profile) {
        if (!profiles) profiles = [NSMutableDictionary dictionary];
        if (profile) prepare(profile);
        profiles[name] = profile;
        NSArray *calls = waiting[name];
        [waiting removeObjectForKey:name];
        for (void (^then)(ArdiaCoreProfile *) in calls) then(profile);
    }];
}

void forgetProfiles(void) {
    profiles = nil;
    waiting = nil;
}

// Reads an icon the engine already has. A page chooses the address, so Bloodia never requests it: it may point at this
// computer or the private network.
void bloodia_stored_icon(uint64_t number, const uint8_t *profile, size_t profileLength, const uint8_t *url, size_t length) {
    NSString *address = text(url, length);
    withProfile(text(profile, profileLength), ^(ArdiaCoreProfile *found) {
        void (^done)(NSDictionary *) = ^(NSDictionary *reply) {
            NSString *png = reply[@"icons"][address][@"png"];
            NSData *file = png ? [[NSData alloc] initWithBase64EncodedString:png options:0] : nil;
            tell((Notice){.kind = NoticeIconFile, .value = number}, file);
        };
        if (!found) return done(nil);
        callService("ac_favicons_get", found, @{@"pages" : @[], @"icons" : @[ address ], @"size" : @32}, done);
    });
}

static void served(void *context, const char *json) {
    tell((Notice){.kind = NoticeServed, .value = (uint64_t)context}, [NSData dataWithBytes:json length:strlen(json)]);
}

void bloodia_service(uint64_t number, const uint8_t *name, size_t nameLength, const uint8_t *profile, size_t profileLength,
                     const uint8_t *args, size_t argsLength) {
    NSString *json = text(args, argsLength);
    Service service = (Service)engineSymbol(text(name, nameLength).UTF8String);
    withProfile(text(profile, profileLength), ^(ArdiaCoreProfile *found) {
        if (!found || !service) return tell((Notice){.kind = NoticeServed, .value = number}, nil);
        service(found.path.UTF8String, json.UTF8String, served, (void *)number);
    });
}
