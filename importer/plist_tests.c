#include "plist.h"
#include <assert.h>

static size_t finish(uint8_t *b, size_t n, const uint16_t *offsets, unsigned count) {
    memcpy(b, "bplist00", 8);
    size_t table = n;
    for (unsigned i = 0; i < count; i++) {
        b[n++] = offsets[i] >> 8;
        b[n++] = offsets[i];
    }
    memset(b + n, 0, 32);
    b[n + 6] = 2; b[n + 7] = 1;
    b[n + 15] = count;
    b[n + 30] = table >> 8; b[n + 31] = table;
    return n + 32;
}

// A dictionary whose value is a chain of arrays. Copies share each child.
static size_t sample(uint8_t *b, unsigned depth, unsigned copies) {
    uint16_t offsets[160];
    size_t n = 8;
    offsets[0] = n;
    b[n++] = 0xd1; b[n++] = 1; b[n++] = 2;
    offsets[1] = n;
    b[n++] = 0x51; b[n++] = 'a';
    for (unsigned i = 0; i < depth; i++) {
        offsets[i + 2] = n;
        b[n++] = 0xa0 + copies;
        for (unsigned j = 0; j < copies; j++) b[n++] = i + 3;
    }
    offsets[2 + depth] = n;
    b[n++] = 0x4f; b[n++] = 0x10; b[n++] = 1; b[n++] = 0;
    return finish(b, n, offsets, depth + 3);
}

// One long key, the rest single letters. All share a longer string value.
static bool dictionary(unsigned keys, unsigned length, bool wide) {
    uint8_t b[1024];
    uint16_t offsets[64] = {8};
    size_t n = 8;
    b[n++] = 0xdf; b[n++] = 0x10; b[n++] = keys;
    for (unsigned i = 1; i <= keys; i++) b[n++] = i;
    for (unsigned i = 1; i <= keys; i++) b[n++] = keys + 1;
    offsets[1] = n;
    b[n++] = wide ? 0x6f : 0x5f; b[n++] = 0x10; b[n++] = length;
    for (unsigned i = 0; i < length; i++) {
        if (wide) b[n++] = 1;
        b[n++] = 'a';
    }
    for (unsigned i = 2; i <= keys; i++) {
        offsets[i] = n;
        b[n++] = 0x51; b[n++] = 'A' + i - 2;
    }
    offsets[keys + 1] = n;
    b[n++] = 0x5f; b[n++] = 0x10; b[n++] = 100;
    memset(b + n, 'v', 100);
    return valid_plist(b, finish(b, n + 100, offsets, keys + 2));
}

int main(void) {
    assert(dictionary(47, 95, false));
    assert(dictionary(48, 96, false));
    assert(!dictionary(49, 96, false));
    assert(!dictionary(48, 97, false));
    assert(dictionary(48, 95, true));
    assert(dictionary(48, 96, true));
    assert(!dictionary(48, 97, true));
    uint8_t b[1024];
    size_t n = sample(b, 1, 2);
    assert(valid_plist(b, n));
    for (size_t i = 0; i < n; i++) {
        assert(!valid_plist(b, i));
        for (unsigned bit = 1; bit < 256; bit <<= 1) {
            b[i] ^= bit;
            bool valid = valid_plist(b, n);
            if (i < 8 || i >= n - 8) assert(!valid);
            b[i] ^= bit;
        }
    }
    b[12] = 'b'; // a change of text is fine
    assert(valid_plist(b, n));
    b[11] = 0x53; // the key would overlap the array
    assert(!valid_plist(b, n));
    b[11] = 0x51;
    b[14] = 4;
    assert(!valid_plist(b, n));
    b[14] = 2; // cycle
    assert(!valid_plist(b, n));
    b[14] = 3;
    b[16] = 0xff; // unknown type
    assert(!valid_plist(b, n));
    b[16] = 0x4f;
    b[17] = 0x13; // length runs into the offset table
    assert(!valid_plist(b, n));
    n = sample(b, 24, 2);
    assert(!valid_plist(b, n));
    n = sample(b, 128, 1);
    assert(valid_plist(b, n));
    n = sample(b, 140, 1);
    assert(!valid_plist(b, n));
}
