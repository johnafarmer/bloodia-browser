#include "bridge.h"

// Extensions in the engine. Whoever makes one writes its name, its texts and its icon, so nothing here reads them: the
// engine's words go to Blood as they are, and app/extension_news.blood checks them. Every question is answered by Blood.

static NSData *words(id value) {
    if (!value || ![NSJSONSerialization isValidJSONObject:@[ value ]]) return nil;
    return [NSJSONSerialization dataWithJSONObject:value options:NSJSONWritingFragmentsAllowed error:nil];
}

static NSString *extensionIn(NSDictionary *news) {
    NSString *ident = news[@"extensionId"];
    return [ident isKindOfClass:NSString.class] ? ident : @"";
}

@implementation BloodiaDelegate (Extensions)
- (void)engine:(id)sender extensionInstallPrompt:(NSDictionary *)prompt profile:(ArdiaCoreProfile *)profile tab:(ArdiaCoreTab *)tab {
    NSString *request = prompt[@"requestId"];
    if (![request isKindOfClass:NSString.class]) return;
    NSData *question = words(prompt);
    if (!question) {
        // Blood can not hear of it, and the engine waits. This is the only answer the bridge gives, and it is no.
        dispatch_async(dispatch_get_main_queue(), ^{ [engineClass() resolveExtensionInstallPrompt:request accepted:NO]; });
        return;
    }
    // A question without a profile must not pass for one of the default profile. Once there are private windows this does not
    // tell them apart: the engine names the normal profile for a question that came from a private page.
    NSString *folder = profile.offTheRecord ? nil : profile.path.lastPathComponent;
    NSMutableData *text = [utf8([NSString stringWithFormat:@"%@\n%@\n", request, folder ?: @"?"]) mutableCopy];
    [text appendData:question];
    tell((Notice){.kind = NoticeExtensionAsked, .page = pageNumber(tab)}, text);
}
- (void)engine:(id)sender extensionInstallFailed:(NSString *)message tab:(id)tab {}
// An extension opens or closes its side panel by its own code.
- (void)engine:(id)sender extensionSidePanel:(NSDictionary *)panel tab:(ArdiaCoreTab *)tab {
    tell((Notice){.kind = NoticePanelAsked, .page = pageNumber(tab), .flags = [panel[@"open"] boolValue]}, utf8(extensionIn(panel)));
}

// An extension opens its own popup. Yes means that Bloodia sees to it, which `app` then decides.
- (BOOL)engine:(id)sender extensionActionPopup:(NSDictionary *)popup tab:(ArdiaCoreTab *)tab {
    uint64_t page = pageNumber(tab);
    if (page) tell((Notice){.kind = NoticeExtensionPopup, .page = page}, utf8(extensionIn(popup)));
    return page != 0;
}

// The person pressed the keys that stand for an extension's button. The engine has asked Blood first whether they are its own.
- (BOOL)engine:(id)sender extensionActionShortcut:(NSDictionary *)shortcut tab:(ArdiaCoreTab *)tab {
    BloodiaPage *page = pageNumbered(pageNumber(tab));
    if (!page.window || tab.profile.offTheRecord) return NO;
    NSString *text = [NSString stringWithFormat:@"%@\n%@", tab.profile.path.lastPathComponent, extensionIn(shortcut)];
    tell((Notice){.kind = NoticeExtensionKey, .window = page.window.ident}, utf8(text));
    return YES;
}
@end

void bloodia_answer_extension(const uint8_t *request, size_t length, bool yes) {
    [engineClass() resolveExtensionInstallPrompt:text(request, length) accepted:yes];
}

// The reply comes like one of `bloodia_service`, and is empty when the page is gone.
void bloodia_ask_extension(uint64_t number, uint64_t page, uint32_t what, const uint8_t *args, size_t length) {
    ArdiaCoreTab *tab = pageNumbered(page).tab;
    NSString *about = text(args, length);
    id reply = nil;
    if (tab && what == ExtensionButtons) {
        id idents = [NSJSONSerialization JSONObjectWithData:utf8(about) options:0 error:nil];
        if ([idents isKindOfClass:NSArray.class]) reply = [tab actionStatesForExtensions:idents];
    }
    if (tab && what == ExtensionPress) reply = [tab executeExtensionAction:about];
    if (tab && what == ExtensionPanel) reply = [tab sidePanelURLForExtension:about];
    tell((Notice){.kind = NoticeServed, .value = number}, words(reply));
}
