#include "bridge.h"

// Text from the engine that may be missing or null.
static NSString *word(id value) { return [value isKindOfClass:NSString.class] ? value : @""; }

static void tellAsk(ArdiaCoreTab *tab, NSDictionary *ask) {
    NSData *json = [NSJSONSerialization dataWithJSONObject:ask options:0 error:nil];
    tell((Notice){.kind = NoticeAsked, .page = pageNumber(tab)}, json);
}

void tellPermission(ArdiaCoreTab *tab, NSDictionary *request) {
    NSArray *things = [request[@"permissions"] isKindOfClass:NSArray.class] ? request[@"permissions"] : @[];
    tellAsk(tab, @{@"id" : word(request[@"id"]), @"origin" : word(request[@"origin"]), @"things" : things});
}

void tellLink(ArdiaCoreTab *tab, NSDictionary *request) {
    tellAsk(tab, @{
        @"id" : word(request[@"id"]), @"origin" : word(request[@"origin"]), @"scheme" : word(request[@"scheme"]),
        @"app" : word(request[@"app"]), @"keeps" : @(word(request[@"remember"]).length > 0)
    });
}

void tellAskGone(NSString *ask) { tell((Notice){.kind = NoticeAskGone}, utf8(ask)); }

// The numbers are those of `Mac.answer_permission`. Any other one gives nothing away.
void bloodia_answer_permission(const uint8_t *ask, size_t length, uint32_t verdict, bool remember) {
    NSString *result = verdict == 1 ? @"accept" : verdict == 2 ? @"deny" : @"dismiss";
    [engineClass() resolvePermission:text(ask, length) result:result remember:remember];
}

void bloodia_answer_link(const uint8_t *ask, size_t length, bool open, bool remember) {
    [engineClass() resolveExternalApp:text(ask, length) open:open remember:remember];
}
