#include "bridge.h"

// The engine's offers to keep a password that was just used. The password stays in the engine: none of this reads it.

// What was last offered on each page: its number, and what the engine said of it.
static NSMutableDictionary<NSNumber *, NSDictionary *> *offered;
static uint64_t lastNumber;

static NSString *word(id value) { return [value isKindOfClass:NSString.class] ? value : @""; }

// The engine tells of one offer after another under no name, so what they are about tells them apart.
static bool same(NSDictionary *one, NSDictionary *other) {
    for (NSString *part in @[@"state", @"origin", @"username", @"federation", @"usernames"])
        if (![one[part] isEqual:other[part]]) return false;
    return true;
}

void tellPasswordOffer(ArdiaCoreTab *tab, NSDictionary *prompt) {
    uint64_t page = pageNumber(tab);
    NSString *state = word(prompt[@"state"]);
    bool changed = [state isEqualToString:@"update"];
    if (!page || !(changed || [state isEqualToString:@"save"])) {
        dispatch_async(dispatch_get_main_queue(), ^{ [tab resolvePasswordPrompt:@"dismiss" username:nil password:nil]; });
        return;
    }
    if (!offered) offered = [NSMutableDictionary dictionary];
    uint64_t number = ++lastNumber;
    offered[@(page)] = @{@"number" : @(number), @"prompt" : [prompt copy]};
    NSArray *users = [prompt[@"usernames"] isKindOfClass:NSArray.class] ? prompt[@"usernames"] : @[];
    NSData *json = [NSJSONSerialization dataWithJSONObject:@{
        @"changed" : @(changed), @"origin" : word(prompt[@"origin"]), @"user" : word(prompt[@"username"]),
        @"users" : users, @"through" : word(prompt[@"federation"])
    } options:0 error:nil];
    tell((Notice){.kind = NoticeOffered, .page = page, .value = number}, json);
}

// The offer that still stands under this number, or nil.
static NSDictionary *standing(BloodiaPage *page, uint64_t number) {
    NSDictionary *offer = offered[@(page.ident)];
    if (!page || [offer[@"number"] unsignedLongLongValue] != number) return nil;
    return same(offer[@"prompt"], page.tab.passwordPrompt) ? offer[@"prompt"] : nil;
}

// The engine lets an offer go when its page moves on, and does not say so.
void checkPasswordOffer(BloodiaPage *page) {
    uint64_t number = [offered[@(page.ident)][@"number"] unsignedLongLongValue];
    if (!number || standing(page, number)) return;
    [offered removeObjectForKey:@(page.ident)];
    tell((Notice){.kind = NoticeOfferGone, .page = page.ident, .value = number}, nil);
}

void forgetPasswordOffer(uint64_t page) { [offered removeObjectForKey:@(page)]; }

// The numbers are those of `Mac.answer_offer`. Any other one keeps nothing.
void bloodia_answer_offer(uint64_t ident, uint64_t number, uint32_t answer, const uint8_t *user, size_t length) {
    BloodiaPage *page = pageNumbered(ident);
    NSDictionary *prompt = standing(page, number);
    if (!prompt) return;
    [offered removeObjectForKey:@(ident)];
    bool changed = [prompt[@"state"] isEqualToString:@"update"];
    NSString *action = changed ? @"nope" : @"dismiss", *name = nil;
    if (answer == 1) {
        action = prompt[@"state"];
        // Another user name than the one typed has to be one of those the engine named.
        name = text(user, length);
        if (![name isEqualToString:prompt[@"username"]] && ![prompt[@"usernames"] containsObject:name]) return;
    } else if (answer == 2 && !changed) action = @"never";
    // Without a password the engine keeps the one it holds.
    [page.tab resolvePasswordPrompt:action username:name password:nil];
}

void bloodia_offer_passwords(const uint8_t *profile, size_t length, bool on) {
    withProfile(text(profile, length), ^(ArdiaCoreProfile *found) { found.passwordsOffered = on; });
}

// The copies that are still wanted, by number.
static NSMutableSet<NSNumber *> *copies;

// What the clipboard held last because of us, or 0, so that only that is cleared.
static NSInteger ourCopy;

static void clearCopy(void) {
    if (ourCopy && NSPasteboard.generalPasteboard.changeCount == ourCopy) [NSPasteboard.generalPasteboard clearContents];
    ourCopy = 0;
}

void forgetCopies(void) {
    copies = nil;
    clearCopy();
}

void bloodia_drop_copy(uint64_t number) { [copies removeObject:@(number)]; }

static void copied(void *context, const char *json) {
    uint64_t number = (uint64_t)context;
    if (![copies containsObject:@(number)]) return;
    [copies removeObject:@(number)];
    NSDictionary *reply = [NSJSONSerialization JSONObjectWithData:[NSData dataWithBytesNoCopy:(void *)json length:strlen(json) freeWhenDone:NO] options:0 error:nil];
    NSString *password = reply[@"password"];
    // The engine has an error, or null when the person called off its question.
    if (![password isKindOfClass:NSString.class]) {
        bool calledOff = [password isKindOfClass:NSNull.class];
        tell((Notice){.kind = NoticeServed, .value = number}, utf8(calledOff ? @"{\"copied\":false}" : @"{}"));
        return;
    }
    NSPasteboard *board = NSPasteboard.generalPasteboard;
    // It stays on this Mac: the person's other devices share the clipboard otherwise.
    [board prepareForNewContentsWithOptions:NSPasteboardContentsCurrentHostOnly];
    // Clipboard histories leave out what has this mark.
    [board setString:@"" forType:@"org.nspasteboard.ConcealedType"];
    bool there = [board setString:password forType:NSPasteboardTypeString];
    NSInteger copy = ourCopy = board.changeCount;
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, 60 * NSEC_PER_SEC), dispatch_get_main_queue(), ^{
        if (copy == ourCopy) clearCopy();
    });
    tell((Notice){.kind = NoticeServed, .value = number}, utf8(there ? @"{\"copied\":true}" : @"{}"));
}

void bloodia_copy_password(uint64_t number, const uint8_t *profile, size_t profileLength, const uint8_t *args, size_t argsLength) {
    NSString *json = text(args, argsLength);
    Service service = (Service)engineSymbol("ac_passwords_reveal");
    if (!copies) copies = [NSMutableSet set];
    [copies addObject:@(number)];
    withProfile(text(profile, profileLength), ^(ArdiaCoreProfile *found) {
        if (!found || !service) return tell((Notice){.kind = NoticeServed, .value = number}, nil);
        service(found.path.UTF8String, json.UTF8String, copied, (void *)number);
    });
}
