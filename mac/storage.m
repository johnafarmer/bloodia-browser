// The engine in Ardia 0.2.53 knows only one service and account. This library belongs to Bloodia's
// browser process. The Mac's loader binds the engine's imports when Bloodia opens the framework.
#import <AppKit/AppKit.h>
#import <Security/Security.h>
#include <dlfcn.h>
#include <mach-o/getsect.h>
#include <objc/runtime.h>

// Only the one-time move can select the previous name. Never add a key for an existing profile.
extern bool chooseStorage(NSString *root, bool fresh, bool *previous);
static bool previous;

#define K(name) ((__bridge id)kSec##name)

static NSDictionary *bloodiaItem(void) {
    return @{K(Class):K(ClassGenericPassword), K(AttrService):@"Bloodia Safe Storage", K(AttrAccount):@"Bloodia"};
}

// Check the file-based login keychain before a first launch can ask macOS to create an item.
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
static bool unlocked(void) {
    SecKeychainRef chain = NULL;
    if (SecKeychainCopyDefault(&chain)) return false;
    SecKeychainStatus state = 0;
    OSStatus status = SecKeychainGetStatus(chain, &state);
    CFRelease(chain);
    return !status && (state & kSecUnlockStateStatus);
}
#pragma clang diagnostic pop

// Chromium can write Local State before requesting the key. Have a readable key first, so even
// a crash at that point leaves a profile that can reopen. Match Chromium's Mac key format.
static bool firstKey(void) {
    NSMutableDictionary *query = [bloodiaItem() mutableCopy];
    query[K(ReturnData)] = @YES;
    CFTypeRef value = NULL;
    OSStatus status = SecItemCopyMatching((__bridge CFDictionaryRef)query, &value);
    if (!status) return [(__bridge_transfer NSData *)value length] > 0;
    if (status != errSecItemNotFound) return false;

    NSMutableData *random = [NSMutableData dataWithLength:16];
    if (SecRandomCopyBytes(kSecRandomDefault, random.length, random.mutableBytes)) return false;
    NSData *key = [random base64EncodedDataWithOptions:0];
    [random resetBytesInRange:NSMakeRange(0, random.length)];
    NSMutableDictionary *add = [bloodiaItem() mutableCopy];
    add[K(AttrAccessible)] = K(AttrAccessibleWhenUnlocked);
    add[K(ValueData)] = key;
    if (SecItemAdd((__bridge CFDictionaryRef)add, NULL)) return false;
    if (SecItemCopyMatching((__bridge CFDictionaryRef)query, &value)) return false;
    return [key isEqualToData:CFBridgingRelease(value)];
}

static bool storageItem(NSDictionary *item) {
    return [item[(__bridge id)kSecClass] isEqual:(__bridge id)kSecClassGenericPassword] &&
           [item[(__bridge id)kSecAttrService] isEqual:@"Ardia Safe Storage"] &&
           [item[(__bridge id)kSecAttrAccount] isEqual:@"Ardia"];
}

// Leave the engine's other query attributes intact.
static NSDictionary *ownItem(NSDictionary *item) {
    if (previous || !storageItem(item)) return item;
    NSMutableDictionary *own = [item mutableCopy];
    [own addEntriesFromDictionary:bloodiaItem()];
    return own;
}

static OSStatus findItem(CFDictionaryRef query, CFTypeRef *result) {
    NSDictionary *item = (__bridge NSDictionary *)query;
    OSStatus status = SecItemCopyMatching((__bridge CFDictionaryRef)ownItem(item), result);
    // Missing keys on a populated profile get Try Again, never Start Over.
    if (status == errSecItemNotFound && storageItem(item)) return errSecNotAvailable;
    return status;
}

static OSStatus addItem(CFDictionaryRef item, CFTypeRef *result) {
    if (storageItem((__bridge NSDictionary *)item)) return errSecInteractionNotAllowed;
    return SecItemAdd(item, result);
}

// Neither the engine nor its recovery dialog may change or delete the key.
static OSStatus updateItem(CFDictionaryRef query, CFDictionaryRef changes) {
    if (storageItem((__bridge NSDictionary *)query)) return errSecParam;
    return SecItemUpdate(query, changes);
}

static OSStatus deleteItem(CFDictionaryRef query) {
    if (storageItem((__bridge NSDictionary *)query)) return errSecParam;
    return SecItemDelete(query);
}

__attribute__((used, section("__DATA,__interpose,interposing")))
static const struct { const void *ours, *system; } routes[] = {
    {findItem, SecItemCopyMatching}, {addItem, SecItemAdd},
    {updateItem, SecItemUpdate}, {deleteItem, SecItemDelete},
};

// macOS can decline interposing. Check the actual addresses in the engine's import table before
// runWithArgc, without calling the keychain. Check again against the source with each engine update.
static bool bound(const void *const *imports, size_t count) {
    for (size_t r = 0; r < sizeof routes / sizeof *routes; ++r) {
        bool seen = false;
        for (size_t i = 0; i < count; ++i) {
            if (imports[i] == routes[r].system) return false;
            if (imports[i] == routes[r].ours) seen = true;
        }
        if (!seen) return false;
    }
    return true;
}

static bool knownEngine(const struct mach_header_64 *image) {
    const struct load_command *cmd = (const void *)(image + 1);
    for (uint32_t i = 0; i < image->ncmds; ++i) {
        if (cmd->cmd == LC_UUID) {
            NSUUID *uuid = [[NSUUID alloc] initWithUUIDBytes:((const struct uuid_command *)cmd)->uuid];
            return [uuid.UUIDString isEqual:@"4C4C44D6-5555-3144-A1EB-C75AF825982D"];
        }
        cmd = (const void *)((const char *)cmd + cmd->cmdsize);
    }
    return false;
}

// ac_safe_storage.mm also names the item in its advice, including which key to delete if damaged.
// Keep its buttons and answers. Only these five modal alerts refer to Bloodia's key.
static void nameStorage(NSAlert *alert) {
    if (![@[@"Ardia can't read its Safe Storage key.", @"Ardia can't open its Safe Storage key.",
            @"Ardia couldn't open its Safe Storage key.", @"Ardia's Safe Storage key is damaged.",
            @"This copy of Ardia can't use your keychain."] containsObject:alert.messageText]) return;
    if ([alert.messageText containsString:@"damaged"]) {
        alert.informativeText = @"Restore your login keychain from a backup, then choose Try Again.";
    } else if (previous && [alert.messageText containsString:@"can't open"]) {
        alert.informativeText = @"Unlock your login keychain and allow Bloodia access, then choose Try Again.";
    }
    alert.messageText = [alert.messageText stringByReplacingOccurrencesOfString:@"Ardia" withString:@"Bloodia"];
    NSString *advice = [alert.informativeText stringByReplacingOccurrencesOfString:@" from ardia.dev" withString:@""];
    alert.informativeText = [advice stringByReplacingOccurrencesOfString:@"Ardia" withString:@"Bloodia"];
}

static NSModalResponse (*runModal)(NSAlert *, SEL);

static NSModalResponse showAlert(NSAlert *alert, SEL selector) {
    nameStorage(alert);
    return runModal(alert, selector);
}

bool bloodiaStorage(Class engine, NSString *root, bool fresh) {
    Dl_info info;
    if (!dladdr((__bridge void *)engine, &info) || !knownEngine(info.dli_fbase)) return false;
    unsigned long bytes = 0;
    const void *const *imports = (const void *)getsectiondata(info.dli_fbase, "__DATA_CONST", "__got", &bytes);
    if (!imports || !bound(imports, bytes / sizeof *imports)) return false;

    Method modal = class_getInstanceMethod(NSAlert.class, @selector(runModal));
    if (!modal) return false;
    runModal = (void *)method_setImplementation(modal, (IMP)showAlert);
    if (!runModal) return false;
    if ([NSProcessInfo.processInfo.arguments containsObject:@"--use-mock-keychain"]) return true;
    if (fresh && (!unlocked() || !firstKey())) return false;
    return chooseStorage(root, fresh, &previous);
}
