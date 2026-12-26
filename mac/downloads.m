#include "bridge.h"

// Downloads in the engine, and downloaded files on this Mac. Blood reads the engine's words itself, in
// app/download_news.blood.
typedef void (*Topic)(void *context, const char *topic, const char *json);

// The engine's questions whether to end the app although files are coming in.
static NSMutableDictionary<NSNumber *, void (^)(BOOL)> *closings;
static uint64_t lastClosing;

static void add(NSMutableData *to, const char *words) { [to appendBytes:words length:strlen(words)]; }

// The engine has one place to tell its news.
static void hear(void *context, const char *topic, const char *json) {
    bool extensions = !strcmp(topic, "extensions.changed") || !strcmp(topic, "extensions.action");
    if (!extensions && strncmp(topic, "downloads.", 10)) return;
    NSMutableData *news = [NSMutableData data];
    add(news, "{\"topic\":\"");
    add(news, topic);
    add(news, "\",\"payload\":");
    add(news, json);
    add(news, "}");
    tell((Notice){.kind = extensions ? NoticeExtensionNews : NoticeDownloads}, news);
}

// Says it in the engine's own way.
static void report(NSString *topic, NSDictionary *payload) {
    NSDictionary *news = @{@"topic" : topic, @"payload" : payload};
    tell((Notice){.kind = NoticeDownloads}, [NSJSONSerialization dataWithJSONObject:news options:0 error:nil]);
}

@implementation BloodiaPage (Downloads)
- (void)tab:(id)tab navigationBecameDownload:(NSString *)url { tell((Notice){.kind = NoticeBecameFile, .page = self.ident}, nil); }
@end

void watchDownloads(ArdiaCoreProfile *profile) {
    void (*listen)(Topic, void *) = (void (*)(Topic, void *))engineSymbol("ac_engine_set_event_sink");
    if (listen) listen(hear, NULL);
    // The engine tells of a profile's downloads once it was asked for them.
    NSString *path = profile.path;
    callService("ac_downloads_list", profile, @{}, ^(NSDictionary *reply) {
        if (reply[@"downloads"]) report(@"downloads.listed", @{@"profile" : path, @"downloads" : reply[@"downloads"]});
    });
}

// A profile is asked for its downloads as it opens.
void bloodia_open_profile(const uint8_t *profile, size_t length) { withProfile(text(profile, length), ^(ArdiaCoreProfile *found) {}); }

void bloodia_command_download(const uint8_t *profile, size_t profileLength, const uint8_t *key, size_t keyLength,
                              const uint8_t *command, size_t commandLength) {
    NSString *name = text(key, keyLength), *word = text(command, commandLength);
    withProfile(text(profile, profileLength), ^(ArdiaCoreProfile *found) {
        if (found) callService("ac_downloads_command", found, @{@"id" : name, @"command" : word}, ^(NSDictionary *reply) {});
    });
}

// Looks for the file, and then opens it or shows it in the Finder, as `use` says.
void bloodia_use_file(uint64_t download, const uint8_t *path, size_t length, uint32_t use) {
    NSString *file = text(path, length);
    if (!file.isAbsolutePath || ![NSFileManager.defaultManager fileExistsAtPath:file]) {
        tell((Notice){.kind = NoticeFileMissing, .value = download}, nil);
        return;
    }
    NSURL *url = [NSURL fileURLWithPath:file];
    if (use == FileOpen) [NSWorkspace.sharedWorkspace openURL:url];
    if (use == FileShow) [NSWorkspace.sharedWorkspace activateFileViewerSelectingURLs:@[ url ]];
}

void bloodia_show_downloads_folder(const uint8_t *profile, size_t length) {
    withProfile(text(profile, length), ^(ArdiaCoreProfile *found) {
        if (found) callService("ac_downloads_settings", found, @{}, ^(NSDictionary *reply) {
            NSString *folder = reply[@"folder"];
            if (folder.isAbsolutePath) [NSWorkspace.sharedWorkspace openURL:[NSURL fileURLWithPath:folder isDirectory:YES]];
        });
    });
}

// An empty `change` only asks.
void bloodia_ask_downloads_folder(const uint8_t *profile, size_t length, const uint8_t *change, size_t changeLength) {
    NSString *folder = text(change, changeLength);
    withProfile(text(profile, length), ^(ArdiaCoreProfile *found) {
        if (!found) return;
        NSString *path = found.path;
        const char *service = folder.length ? "ac_downloads_set_settings" : "ac_downloads_settings";
        callService(service, found, folder.length ? @{@"folder" : folder} : @{}, ^(NSDictionary *reply) {
            if (reply[@"folder"]) report(@"downloads.folder", @{@"profile" : path, @"folder" : reply[@"folder"], @"managed" : reply[@"managed"] ?: @NO});
        });
    });
}

void askClosing(void (^answer)(BOOL leave)) {
    if (!closings) closings = [NSMutableDictionary dictionary];
    closings[@(++lastClosing)] = [answer copy];
    tell((Notice){.kind = NoticeClosingAsked, .value = lastClosing}, nil);
}

void bloodia_answer_closing(uint64_t request, bool leave) {
    void (^answer)(BOOL) = closings[@(request)];
    [closings removeObjectForKey:@(request)];
    if (answer) answer(leave);
}
