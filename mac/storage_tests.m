// Build as a separate executable. No keychain calls leave this test.
#import <AppKit/AppKit.h>
#import <Security/Security.h>
#include <assert.h>

static NSDictionary *sent;
static NSData *stored;
static OSStatus failure;
static int adds;
static OSStatus record(CFDictionaryRef item, CFTypeRef *result) {
    sent = (__bridge NSDictionary *)item;
    if (failure) return failure;
    if (!stored) return errSecItemNotFound;
    if (result) *result = CFBridgingRetain(stored);
    return errSecSuccess;
}

static bool denyAdd, denyReadback;
static OSStatus save(CFDictionaryRef item, CFTypeRef *result) {
    NSDictionary *entry = (__bridge NSDictionary *)item;
    assert([entry[(__bridge id)kSecAttrService] isEqual:@"Bloodia Safe Storage"]);
    assert([entry[(__bridge id)kSecAttrAccount] isEqual:@"Bloodia"]);
    assert(!stored);
    ++adds;
    if (denyAdd) return errSecAuthFailed;
    stored = entry[(__bridge id)kSecValueData];
    if (denyReadback) failure = errSecInteractionNotAllowed;
    return errSecSuccess;
}

#define SecItemCopyMatching record
#define SecItemAdd save
#define SecItemUpdate(query, changes) (abort(), errSecParam)
#define SecItemDelete(query) (abort(), errSecParam)
#import "storage.m"

bool chooseStorage(NSString *root, bool fresh, bool *old) { abort(); }

int main(void) {
    @autoreleasepool {
        id service = (__bridge id)kSecAttrService, account = (__bridge id)kSecAttrAccount;
        NSDictionary *old = @{(__bridge id)kSecClass:(__bridge id)kSecClassGenericPassword,
                              service:@"Ardia Safe Storage", account:@"Ardia"};
        CFDictionaryRef item = (__bridge CFDictionaryRef)old;
        NSMutableDictionary *other = [old mutableCopy];
        other[account] = @"other";
        findItem((__bridge CFDictionaryRef)other, NULL);
        assert(sent == other);

        for (int legacy = 0; legacy <= 1; ++legacy) {
            previous = legacy;
            assert(findItem(item, NULL) == errSecNotAvailable);
            assert([sent[service] isEqual:legacy ? @"Ardia Safe Storage" : @"Bloodia Safe Storage"]);
            assert([sent[account] isEqual:legacy ? @"Ardia" : @"Bloodia"]);
            assert([old[account] isEqual:@"Ardia"]);
            sent = nil;
            assert(addItem(item, NULL) == errSecInteractionNotAllowed && !sent);
            assert(updateItem(item, item) == errSecParam && deleteItem(item) == errSecParam);
        }
        const void *imports[] = {findItem, addItem, updateItem, deleteItem, SecItemDelete};
        assert(bound(imports, 4) && !bound(imports, 3) && !bound(imports, 5));

        previous = false;
        failure = errSecInteractionNotAllowed;
        assert(!firstKey() && !adds);
        failure = 0;
        denyAdd = true;
        assert(!firstKey() && !stored && adds == 1);
        denyAdd = false;
        denyReadback = true;
        assert(!firstKey() && stored && adds == 2);
        failure = 0;
        assert(firstKey() && adds == 2);
        assert([sent[account] isEqual:@"Bloodia"] && [sent[service] isEqual:@"Bloodia Safe Storage"]);
        stored = nil;
        denyReadback = false;
        assert(firstKey() && adds == 3);
        assert([[NSData alloc] initWithBase64EncodedData:stored options:0].length == 16);
        assert(firstKey() && adds == 3);
    }
}
