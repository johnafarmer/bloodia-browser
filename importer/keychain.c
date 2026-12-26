// macOS: the browser's item in the login keychain. macOS asks the person in a box of its own, which names Bloodia, and has the
// asking thread stand still until they answer. Nothing can close that box, so it gets a thread of its own that may be left behind.
#include "keys.h"
#include <Security/Security.h>
#include <poll.h>
#include <pthread.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    pthread_mutex_t lock;
    pthread_cond_t answered;
    bool over, left;
    int result;
    CFDictionaryRef query;
    uint8_t key[4096];
} Question;

static void drop(Question *q) {
    memset_s(q->key, sizeof q->key, 0, sizeof q->key);
    CFRelease(q->query);
    pthread_cond_destroy(&q->answered);
    pthread_mutex_destroy(&q->lock);
    free(q);
}

static int meaning(OSStatus status) {
    if (status == errSecItemNotFound || status == errSecNoDefaultKeychain) return KEY_MISSING;
    // A password that was wrong too often counts as a no.
    return status == errSecUserCanceled || status == errSecAuthFailed ? KEY_REFUSED : KEY_LOCKED;
}

static void *ask(void *given) {
    Question *q = given;
    CFTypeRef found = NULL;
    OSStatus status = SecItemCopyMatching(q->query, &found);
    pthread_mutex_lock(&q->lock);
    q->result = status ? meaning(status) : KEY_MISSING;
    if (!status && found && CFGetTypeID(found) == CFDataGetTypeID()) {
        size_t size = (size_t)CFDataGetLength(found);
        uint8_t *bytes = (uint8_t *)CFDataGetBytePtr(found);
        if (size && size <= sizeof q->key) {
            memcpy(q->key, bytes, size);
            q->result = (int)size;
        }
        if (size) memset_s(bytes, size, 0, size);
    }
    if (found) CFRelease(found);
    q->over = true;
    bool left = q->left;
    pthread_cond_signal(&q->answered);
    pthread_mutex_unlock(&q->lock);
    if (left) drop(q);
    return NULL;
}

static CFDictionaryRef query_for(const char *service, const char *account) {
    CFStringRef of = CFStringCreateWithCString(NULL, service, kCFStringEncodingUTF8);
    CFStringRef by = CFStringCreateWithCString(NULL, account, kCFStringEncodingUTF8);
    const void *names[] = {kSecClass, kSecAttrService, kSecAttrAccount, kSecReturnData};
    const void *values[] = {kSecClassGenericPassword, of, by, kCFBooleanTrue};
    CFDictionaryRef query = of && by ? CFDictionaryCreate(NULL, names, values, 4, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks) : NULL;
    if (of) CFRelease(of);
    if (by) CFRelease(by);
    return query;
}

// macOS says nothing of a closed end to one who asks for nothing.
static bool called_off(int out) {
    struct pollfd end = {.fd = out, .events = POLLIN};
    return poll(&end, 1, 0) > 0;
}

int bloodia_browser_key(int out, const char *service, const char *account, const char *application, uint8_t *key, size_t room) {
    (void)application;
    // Nothing is touched for a question that was off before it began.
    if (called_off(out)) return KEY_CALLED_OFF;
    Question *q = calloc(1, sizeof *q);
    if (!q) return KEY_LOCKED;
    if (!(q->query = query_for(service, account))) return free(q), KEY_LOCKED;
    pthread_mutex_init(&q->lock, NULL);
    pthread_cond_init(&q->answered, NULL);
    pthread_t thread;
    if (pthread_create(&thread, NULL, ask, q)) return drop(q), KEY_LOCKED;
    pthread_detach(thread);
    pthread_mutex_lock(&q->lock);
    while (!q->over && !called_off(out)) {
        struct timespec beat = {.tv_nsec = 200000000};
        pthread_cond_timedwait_relative_np(&q->answered, &q->lock, &beat);
    }
    if (!q->over) {
        // Whatever the person says now, nobody hears it.
        q->left = true;
        pthread_mutex_unlock(&q->lock);
        return KEY_CALLED_OFF;
    }
    int result = q->result;
    if (result > (int)room) result = KEY_MISSING;
    if (result > 0) memcpy(key, q->key, (size_t)result);
    pthread_mutex_unlock(&q->lock);
    drop(q);
    return called_off(out) ? KEY_CALLED_OFF : result;
}

// Bloodia does not start without its own key in the keychain.
int bloodia_keeps_keys(int out) {
    (void)out;
    return 1;
}
