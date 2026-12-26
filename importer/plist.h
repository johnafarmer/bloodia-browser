#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

// Safari writes binary property lists. Validate their layout before asking
// CoreFoundation to allocate anything. The index borrows the input bytes.
typedef struct {
    uint32_t start, size;
    uint8_t kind;
} PlistObject;

typedef struct {
    const uint8_t *bytes;
    PlistObject *objects;
    size_t count, width, visits_left, bytes_left;
} PlistIndex;

// Dictionary construction may compare every pair of keys. Each entry
// uses two visits, even when dictionaries are shared across the tree.
enum { PLIST_MAX_KEYS = 48, PLIST_MAX_KEY_UNITS = 96 };

static uint64_t plist_uint(const uint8_t *p, size_t width) {
    uint64_t n = 0;
    for (size_t i = 0; i < width; i++) n = (n << 8) | p[i];
    return n;
}

// The low nibble is a length, or 15 followed by a sized integer.
// Dictionaries store all the keys first, then the same number of values.
static bool plist_object(PlistIndex *p, size_t pos, size_t end, PlistObject *out) {
    const uint8_t *b = p->bytes;
    uint8_t tag = b[pos++], kind = tag >> 4;
    uint64_t n = tag & 15, unit = 1;
    switch (kind) {
        case 0: if (tag != 8 && tag != 9) return false; n = 0; break; // booleans
        case 1: if (n > 4) return false; n = 1u << n; break; // integer
        case 2: if (n != 2 && n != 3) return false; n = 1u << n; break; // real
        case 3: if (tag != 0x33) return false; n = 8; break; // date
        case 4: case 5: case 6: case 10: case 13: // data, ASCII, UTF-16, array, dictionary
            if (n == 15) {
                if (pos == end || b[pos] < 0x10 || b[pos] > 0x13) return false;
                size_t width = 1u << (b[pos++] & 15);
                if (width > end - pos) return false;
                n = plist_uint(b + pos, width);
                pos += width;
            }
            if (kind == 6) unit = 2;
            if (kind == 10) unit = p->width;
            if (kind == 13) {
                if (n > PLIST_MAX_KEYS) return false;
                unit = 2 * p->width;
            }
            break;
        default: return false;
    }
    if (n > (end - pos) / unit) return false;
    *out = (PlistObject){(uint32_t)pos, (uint32_t)(n * unit), kind};
    return true;
}

// Charge each occurrence, including repeated references. A folder takes two
// levels (dictionary and children), with a few more for the root and leaf.
static bool plist_walk(PlistIndex *p, uint64_t id, unsigned depth, bool key) {
    if (id >= p->count || depth > 2 * 64 + 8 || !p->visits_left) return false;
    PlistObject o = p->objects[id];
    if (key) {
        if (o.kind != 5 && o.kind != 6) return false;
        if (o.size > PLIST_MAX_KEY_UNITS * (o.kind == 6 ? 2u : 1u)) return false;
    }
    if (o.size > p->bytes_left) return false;
    p->visits_left--;
    p->bytes_left -= o.size;
    if (o.kind == 10 || o.kind == 13) {
        for (size_t i = 0; i < o.size; i += p->width) {
            uint64_t child = plist_uint(p->bytes + o.start + i, p->width);
            if (!plist_walk(p, child, depth + 1, o.kind == 13 && i < o.size / 2)) return false;
        }
    }
    return true;
}

static bool valid_plist(const uint8_t *bytes, size_t n) {
    if (n < 42 || n > (32u << 20) || memcmp(bytes, "bplist00", 8)) return false;
    const uint8_t *trailer = bytes + n - 32;
    size_t off = trailer[6], ref = trailer[7];
    uint64_t count = plist_uint(trailer + 8, 8), root = plist_uint(trailer + 16, 8);
    uint64_t table = plist_uint(trailer + 24, 8);
    if (!off || off > 8 || !ref || ref > 8 || root >= count || count > 1000000 ||
        table < 9 || table > n - 32 || count * off != n - 32 - table ||
        (ref < 8 && count >> (8 * ref)) || (off < 8 && table >> (8 * off))) return false;

    PlistIndex p = {bytes, calloc(count, sizeof(PlistObject)), count, ref, 2000000, 64u << 20};
    if (!p.objects) return false;
    // Safari stores objects in offset order. No header or payload may
    // start inside another object, even if the offset table has gaps.
    size_t end = 8;
    bool ok = true;
    for (size_t i = 0; i < count; i++) {
        uint64_t start = plist_uint(bytes + table + i * off, off);
        PlistObject *o = &p.objects[i];
        if (start < end || start >= table || !plist_object(&p, start, table, o)) { ok = false; break; }
        end = o->start + o->size;
    }
    ok = ok && p.objects[root].kind == 13 && plist_walk(&p, root, 0, false);
    free(p.objects);
    return ok;
}
