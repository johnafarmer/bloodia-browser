#include "bridge.h"

static NSMutableDictionary<NSString *, ArdiaCoreProfile *> *profiles;
static NSMutableDictionary<NSString *, NSMutableArray *> *waiting;

typedef void (*Reply)(void *context, const char *json);
typedef void (*Service)(const char *profile, const char *args, Reply reply, void *context);
typedef void (*Topic)(void *context, const char *topic, const char *json);

static void ignore(void *context, const char *json) {}

static void call(const char *name, NSString *profile, NSDictionary *args) {
    Service service = (Service)engineSymbol(name);
    NSData *json = [NSJSONSerialization dataWithJSONObject:args options:0 error:nil];
    if (service) service(profile.UTF8String, text(json.bytes, json.length).UTF8String, ignore, NULL);
}

// Bloodia keeps no downloads yet, so each is cancelled as it starts.
static void hear(void *context, const char *topic, const char *json) {
    if (strcmp(topic, "downloads.changed")) return;
    NSDictionary *news = [NSJSONSerialization JSONObjectWithData:[NSData dataWithBytes:json length:strlen(json)] options:0 error:nil];
    NSDictionary *item = news[@"download"];
    if (![item[@"state"] isEqual:@"downloading"]) return;
    call("ac_downloads_command", news[@"profile"], @{@"id" : item[@"id"], @"command" : @"cancel"});
    tellRefused(nil, RefusedDownload);
}

static void prepare(ArdiaCoreProfile *profile) {
    // The engine would offer to keep these, and Bloodia has no screen to answer on.
    profile.passwordsOffered = NO;
    profile.addressesAutofilled = NO;
    profile.cardsAutofilled = NO;
    void (*listen)(Topic, void *) = (void (*)(Topic, void *))engineSymbol("ac_engine_set_event_sink");
    if (listen) listen(hear, NULL);
    // The engine tells of a profile's downloads once it was asked for them.
    call("ac_downloads_list", profile.path, @{});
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

static void answer(void *context, const char *json) {
    void (^done)(NSDictionary *) = CFBridgingRelease(context);
    done([NSJSONSerialization JSONObjectWithData:[NSData dataWithBytes:json length:strlen(json)] options:0 error:nil]);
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
        Service service = (Service)engineSymbol("ac_favicons_get");
        if (!found || !service) return done(nil);
        NSDictionary *args = @{@"pages" : @[], @"icons" : @[ address ], @"size" : @32};
        NSData *json = [NSJSONSerialization dataWithJSONObject:args options:0 error:nil];
        service(found.path.UTF8String, text(json.bytes, json.length).UTF8String, answer, (void *)CFBridgingRetain([done copy]));
    });
}
