// Remove this file once the existing profile has its own keychain item.
#define __STDC_WANT_LIB_EXT1__ 1
#import <AppKit/AppKit.h>
#import <Security/Security.h>
#include <CommonCrypto/CommonCrypto.h>
#include <dlfcn.h>
#include <os/log.h>
#include <sqlite3.h>
#include <sys/stat.h>

// The item lives in the file-based login keychain. Its access list requires the older API.
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
#define K(name) ((__bridge id)kSec##name)

static bool absent(NSString *path) {
    struct stat s;
    return lstat(path.fileSystemRepresentation, &s) != 0 && errno == ENOENT;
}

static bool noArdia(NSString *support) {
    for (NSString *identifier in @[@"com.ardia.browser", @"dev.ardia.browser"]) {
        if ([NSWorkspace.sharedWorkspace URLForApplicationWithBundleIdentifier:identifier] ||
            !absent([support stringByAppendingPathComponent:identifier])) return false;
    }
    return absent([support stringByAppendingPathComponent:@"Ardia"]) &&
           absent([support stringByAppendingPathComponent:@"Ardia GPUI"]) &&
           absent(@"/Applications/Ardia.app") &&
           absent([NSHomeDirectory() stringByAppendingPathComponent:@"Applications/Ardia.app"]);
}

// The public trusted-app data can be just a path. Require the exact signing requirement instead.
// This Security symbol is private. Without it, leave the profile on its existing key.
static bool ourSignature(SecTrustedApplicationRef app) {
    OSStatus (*copyRule)(SecTrustedApplicationRef, SecRequirementRef *) =
        dlsym(RTLD_DEFAULT, "SecTrustedApplicationCopyRequirement");
    SecRequirementRef rule = NULL, ours = NULL;
    SecCodeRef self = NULL;
    CFDataRef a = NULL, b = NULL;
    bool ok = copyRule && !copyRule(app, &rule) && rule &&
        !SecCodeCopySelf(0, &self) && !SecCodeCheckValidity(self, 0, rule) &&
        !SecCodeCopyDesignatedRequirement((SecStaticCodeRef)self, 0, &ours) &&
        !SecRequirementCopyData(rule, 0, &a) && !SecRequirementCopyData(ours, 0, &b) && CFEqual(a, b);
    if (a) CFRelease(a);
    if (b) CFRelease(b);
    if (ours) CFRelease(ours);
    if (self) CFRelease(self);
    if (rule) CFRelease(rule);
    return ok;
}

static bool onlyBloodia(SecKeychainItemRef item) {
    SecAccessRef access;
    if (!item || SecKeychainItemCopyAccess(item, &access)) return false;
    CFArrayRef entries = NULL;
    OSStatus status = SecAccessCopyACLList(access, &entries);
    CFRelease(access);
    if (status) return false;
    bool found = false;
    for (id entry in (NSArray *)CFBridgingRelease(entries)) {
        SecACLRef acl = (__bridge SecACLRef)entry;
        NSArray *rights = CFBridgingRelease(SecACLCopyAuthorizations(acl));
        if (!rights || [rights containsObject:K(ACLAuthorizationAny)]) return false;
        if (![rights containsObject:K(ACLAuthorizationDecrypt)]) continue;
        CFArrayRef apps = NULL;
        SecKeychainPromptSelector selector;
        CFStringRef label = NULL;
        if (SecACLCopyContents(acl, &apps, &label, &selector)) return false;
        if (label) CFRelease(label);
        NSArray *trusted = CFBridgingRelease(apps);
        if (trusted.count != 1 || !ourSignature((__bridge SecTrustedApplicationRef)trusted[0])) return false;
        found = true;
    }
    return found;
}

// Chromium's Mac v10 format. A decrypted cookie starts with the SHA-256 of its host.
// Check one row of Bloodia's own database in memory. Never return the cookie.
static bool matchesCookie(sqlite3_stmt *row, NSData *password) {
    if (password.length != 24 || sqlite3_step(row) != SQLITE_ROW) return false;
    const unsigned char *host = sqlite3_column_text(row, 0);
    const unsigned char *blob = sqlite3_column_blob(row, 1);
    int size = sqlite3_column_bytes(row, 1);
    if (!host || !blob || size <= 3 || memcmp(blob, "v10", 3)) return false;
    unsigned char hash[CC_SHA256_DIGEST_LENGTH], key[kCCKeySizeAES128];
    CC_SHA256(host, sqlite3_column_bytes(row, 0), hash);
    NSMutableData *plain = [NSMutableData dataWithLength:size];
    size_t written = 0;
    bool ok = !CCKeyDerivationPBKDF(kCCPBKDF2, password.bytes, password.length, (const uint8_t *)"saltysalt",
                                   9, kCCPRFHmacAlgSHA1, 1003, key, sizeof key) &&
        !CCCrypt(kCCDecrypt, kCCAlgorithmAES, kCCOptionPKCS7Padding, key, sizeof key,
                 "                ", blob + 3, size - 3, plain.mutableBytes, plain.length, &written) &&
        written >= sizeof hash && !memcmp(plain.bytes, hash, sizeof hash);
    memset_s(key, sizeof key, 0, sizeof key);
    [plain resetBytesInRange:NSMakeRange(0, plain.length)];
    return ok;
}

static bool opensProfile(NSString *root, NSData *password) {
    NSString *path = [root stringByAppendingPathComponent:@"Chromium/Default/Cookies"];
    sqlite3 *db = NULL;
    sqlite3_stmt *row = NULL;
    const char *sql = "SELECT host_key,encrypted_value FROM cookies WHERE length(encrypted_value)>0 LIMIT 1";
    bool ok = sqlite3_open_v2(path.fileSystemRepresentation, &db, SQLITE_OPEN_READONLY | SQLITE_OPEN_NOFOLLOW, NULL) == SQLITE_OK &&
        sqlite3_prepare_v2(db, sql, -1, &row, NULL) == SQLITE_OK && matchesCookie(row, password);
    sqlite3_finalize(row);
    sqlite3_close(db);
    return ok;
}

static NSData *readKey(NSDictionary *item) {
    NSMutableDictionary *query = [item mutableCopy];
    query[K(ReturnData)] = @YES;
    CFTypeRef value = NULL;
    if (SecItemCopyMatching((__bridge CFDictionaryRef)query, &value)) return nil;
    return CFBridgingRelease(value);
}

static const char *copyKey(NSString *root) {
    NSDictionary *ours = @{K(Class):K(ClassGenericPassword), K(AttrService):@"Bloodia Safe Storage", K(AttrAccount):@"Bloodia"};
    OSStatus status = SecItemCopyMatching((__bridge CFDictionaryRef)ours, NULL);
    // A crash between the add and the marker leaves both items. Verify the copy without touching the old one.
    if (!status) return opensProfile(root, readKey(ours)) ? NULL : "unconfirmed copy";
    if (status != errSecItemNotFound) return "checking new item";
    if (!noArdia(root.stringByDeletingLastPathComponent)) return "other browser present";
    if (absent([root stringByAppendingPathComponent:@"Chromium/Default/Cookies"])) return "no saved cookies";

    NSDictionary *query = @{K(Class):K(ClassGenericPassword), K(AttrService):@"Ardia Safe Storage", K(AttrAccount):@"Ardia",
                            K(ReturnAttributes):@YES, K(ReturnRef):@YES, K(MatchLimit):K(MatchLimitAll)};
    CFTypeRef result = NULL;
    if (SecItemCopyMatching((__bridge CFDictionaryRef)query, &result)) return "checking old item";
    NSArray *matches = CFBridgingRelease(result);
    if (![matches isKindOfClass:NSArray.class] || matches.count != 1) return "ambiguous old item";
    NSDictionary *item = matches[0];
    if (![item[K(AttrService)] isEqual:query[K(AttrService)]] ||
        ![item[K(AttrAccount)] isEqual:query[K(AttrAccount)]]) return "unexpected old item";
    NSDate *created = item[K(AttrCreationDate)];
    NSDate *folder = [NSFileManager.defaultManager attributesOfItemAtPath:root error:nil].fileCreationDate;
    if (!created || !folder || [created compare:folder] != NSOrderedDescending) return "creation order";
    id ref = item[K(ValueRef)];
    if (!onlyBloodia((__bridge SecKeychainItemRef)ref)) return "signing access list";

    // Read the exact item checked above, never a new match by name.
    UInt32 length = 0;
    void *bytes = NULL;
    if (SecKeychainItemCopyContent((__bridge SecKeychainItemRef)ref, NULL, NULL, &length, &bytes)) return "silent read";
    NSData *key = [NSData dataWithBytes:bytes length:length];
    SecKeychainItemFreeContent(NULL, bytes);
    if (!opensProfile(root, key)) return "cookie check";
    NSMutableDictionary *copy = [ours mutableCopy];
    copy[K(ValueData)] = key;
    if (SecItemAdd((__bridge CFDictionaryRef)copy, NULL)) return "adding copy";
    return [key isEqualToData:readKey(ours)] ? NULL : "reading back copy";
}

// Remember which profiles use the new name, even if the keychain is later locked or the item disappears.
// The marker contains no key. Put it outside Chromium so the engine still recognizes an empty profile.
bool chooseStorage(NSString *root, bool fresh, bool *previous) {
    NSString *marker = [root stringByAppendingPathComponent:@".bloodia-safe-storage"];
    if (!absent(marker)) return true;
    if (fresh) return mkdir(marker.fileSystemRepresentation, 0700) == 0;
    NSString *home = [NSHomeDirectory() stringByAppendingPathComponent:@"Library/Application Support/Bloodia"];
    if (![root isEqualToString:home]) return true;

    Boolean allowed;
    const char *problem = "suppressing prompts";
    if (!SecKeychainGetUserInteractionAllowed(&allowed) && !SecKeychainSetUserInteractionAllowed(false)) {
        @autoreleasepool { problem = copyKey(root); }
        SecKeychainSetUserInteractionAllowed(allowed);
    }
    if (!problem && mkdir(marker.fileSystemRepresentation, 0700) && errno != EEXIST) problem = "recording copy";
    if (problem) {
        fprintf(stderr, "Bloodia: keeping previous storage name (%s)\n", problem);
        os_log(OS_LOG_DEFAULT, "Bloodia: keeping previous storage name (%{public}s)", problem);
        *previous = true;
    }
    return true;
}
