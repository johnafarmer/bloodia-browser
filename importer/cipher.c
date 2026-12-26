// AES and 3DES in CBC mode, with which other browsers lock passwords. Blood's library has neither. The system does the work:
// CommonCrypto on a Mac, and on Linux NSS, which the engine brings along.
#define _DEFAULT_SOURCE
#define __STDC_WANT_LIB_EXT1__ 1
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

enum { WRONG = -1, NO_CIPHER = -2 };

#ifdef __APPLE__
#include <CommonCrypto/CommonCryptor.h>

static void wipe(void *bytes, size_t size) { memset_s(bytes, size, 0, size); }

static int decrypt(bool triple, const uint8_t *key, size_t key_size, const uint8_t *iv, const uint8_t *sealed, size_t size, uint8_t *plain) {
    size_t made = 0;
    return CCCrypt(kCCDecrypt, triple ? kCCAlgorithm3DES : kCCAlgorithmAES, 0, key, key_size, iv, sealed, size, plain, size, &made) ==
        kCCSuccess && made == size ? 0 : WRONG;
}
#else
#include <dlfcn.h>
#include <pthread.h>

static void wipe(void *bytes, size_t size) { explicit_bzero(bytes, size); }

typedef struct { int type; const uint8_t *bytes; unsigned size; } Item; // SECItem

#define NSS(X) \
    X(void *, NSS_InitContext, (const char *, const char *, const char *, const char *, void *, uint32_t)) \
    X(int, NSS_ShutdownContext, (void *)) \
    X(void *, PK11_GetInternalSlot, (void)) \
    X(void, PK11_FreeSlot, (void *)) \
    X(void *, PK11_ImportSymKey, (void *, unsigned long, int, unsigned long, Item *, void *)) \
    X(void, PK11_FreeSymKey, (void *)) \
    X(int, PK11_Decrypt, (void *, unsigned long, Item *, uint8_t *, unsigned *, unsigned, const uint8_t *, unsigned))

#define FIELD(result, name, args) result (*name) args;
static struct { NSS(FIELD) } nss;
static bool loaded;

static void load(void) {
    void *lib = dlopen("libnss3.so", RTLD_NOW | RTLD_LOCAL);
    if (!lib) return;
#define FIND(result, name, args) \
    if (!(*(void **)&nss.name = dlsym(lib, #name))) return;
    NSS(FIND)
    loaded = true;
}

static int decrypt(bool triple, const uint8_t *key, size_t key_size, const uint8_t *iv, const uint8_t *sealed, size_t size, uint8_t *plain) {
    static pthread_once_t once = PTHREAD_ONCE_INIT;
    pthread_once(&once, load);
    if (!loaded) return NO_CIPHER;
    // A use of its own beside the engine's: no certificates, no modules, nothing read from disk and nothing written.
    void *context = nss.NSS_InitContext("", "", "", "", NULL, 0x3f);
    if (!context) return NO_CIPHER;
    int result = NO_CIPHER;
    unsigned long how = triple ? 0x133 : 0x1082; // CKM_DES3_CBC, CKM_AES_CBC
    Item secret = {0, key, (unsigned)key_size}, start = {0, iv, triple ? 8 : 16};
    void *slot = nss.PK11_GetInternalSlot();
    // PK11_OriginUnwrap, CKA_DECRYPT
    void *made = slot ? nss.PK11_ImportSymKey(slot, how, 4, 0x105, &secret, NULL) : NULL;
    if (made) {
        unsigned n = 0;
        result = nss.PK11_Decrypt(made, how, &start, plain, &n, (unsigned)size, sealed, (unsigned)size) == 0 && n == size ? 0 : WRONG;
        nss.PK11_FreeSymKey(made);
    }
    if (slot) nss.PK11_FreeSlot(slot);
    nss.NSS_ShutdownContext(context);
    return result;
}
#endif

// Opens `sealed` into `plain`, which is as long, and returns how much of it is text. What follows is zero. After an error all
// of it is. A wrong key mostly shows in the padding, but one time in some two hundred it does not.
int bloodia_decrypt(uint32_t triple, const uint8_t *key, size_t key_size, const uint8_t *iv, size_t iv_size, const uint8_t *sealed,
    size_t size, uint8_t *plain, size_t room) {
    size_t block = triple ? 8 : 16;
    bool fits = triple ? key_size == 24 : key_size == 16 || key_size == 32;
    if (!fits || iv_size != block || !size || size % block || size > 1 << 20 || room != size) {
        wipe(plain, room);
        return WRONG;
    }
    int result = decrypt(triple, key, key_size, iv, sealed, size, plain);
    size_t pad = result ? 0 : plain[size - 1];
    if (!result && (!pad || pad > block)) result = WRONG;
    for (size_t i = 0; !result && i < pad; i++) if (plain[size - 1 - i] != pad) result = WRONG;
    if (result) {
        wipe(plain, size);
        return result;
    }
    wipe(plain + size - pad, pad);
    return (int)(size - pad);
}
