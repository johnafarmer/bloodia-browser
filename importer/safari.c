#include "profile.h"
#include <stdlib.h>
#include <stdbool.h>
#include <string.h>

// The strings stay in the immutable property list until close. Only bounded
// UTF-8 bytes and these five numbers reach Blood.
typedef struct { uint64_t position, bar, added, title, address; } PlistInfo;

#ifdef __APPLE__
#include "plist.h"
#include <CoreFoundation/CoreFoundation.h>

typedef struct {
    CFStringRef title, address;
    uint64_t position, bar, added;
} Entry;

enum { MAX_ENTRIES = 100000 };
typedef struct {
    CFPropertyListRef root;
    size_t visited, count, left;
    Entry entries[MAX_ENTRIES];
} List;

#define IS(value, type) ((value) && CFGetTypeID(value) == CF##type##GetTypeID())
#define GET(value, key) field(value, CFSTR(key))
static CFTypeRef field(CFTypeRef value, CFStringRef key) {
    return IS(value, Dictionary) ? CFDictionaryGetValue(value, key) : NULL;
}

static int equals(CFTypeRef value, CFStringRef name) {
    return IS(value, String) && CFEqual(value, name);
}

static int bookmarks(List *list, CFTypeRef children, unsigned depth, int bar, int top) {
    if (!IS(children, Array) || depth > 64) return DAMAGED;
    CFIndex count = CFArrayGetCount(children);
    for (CFIndex i = 0; i < count; i++) {
        if (++list->visited > MAX_ENTRIES) return DAMAGED;
        CFTypeRef node = CFArrayGetValueAtIndex(children, i);
        CFTypeRef type = GET(node, "WebBookmarkType");
        if (equals(type, CFSTR("WebBookmarkTypeList"))) {
            CFTypeRef title = GET(node, "Title"), key = GET(node, "WebBookmarkIdentifier");
            CFTypeRef kids = GET(node, "Children");
            // Safari omits Children for an empty list, including BookmarksMenu.
            if (kids && !IS(kids, Array)) return DAMAGED;
            int empty = !kids || !CFArrayGetCount(kids);
            if (top && key && empty) continue;
            if (!key) key = title;
            if (top && equals(key, CFSTR("BookmarksBar"))) {
                if (!empty && bookmarks(list, kids, 0, 1, 0)) return DAMAGED;
                continue;
            }
            if (top && empty && (equals(key, CFSTR("BookmarksMenu")) || equals(key, CFSTR("com.apple.ReadingList")))) continue;
            if (top && equals(key, CFSTR("BookmarksMenu"))) title = CFSTR("Bookmarks Menu");
            if (top && equals(key, CFSTR("com.apple.ReadingList"))) title = CFSTR("Reading List");
            list->entries[list->count++] = (Entry){title, NULL, depth, bar, 0};
            if (!empty && bookmarks(list, kids, depth + 1, bar, 0)) return DAMAGED;
        } else if (equals(type, CFSTR("WebBookmarkTypeLeaf"))) {
            CFTypeRef url = GET(node, "URLString"), title = GET(GET(node, "URIDictionary"), "title");
            CFTypeRef date = GET(GET(node, "ReadingList"), "DateAdded");
            if (!IS(date, Date)) date = GET(node, "dateAdded");
            double seconds = IS(date, Date) ? CFDateGetAbsoluteTime(date) + kCFAbsoluteTimeIntervalSince1970 : 0;
            uint64_t added = seconds > 0 && seconds < 9e12 ? (uint64_t)(seconds * 1000) : 0;
            // Keep a missing address distinct from a folder.
            list->entries[list->count++] = (Entry){title ? title : url, url ? url : CFSTR(""), depth, bar, added};
        }
    }
    return 0;
}

// A window needs an explicit false Boolean. Missing, conflicting and
// ill-typed flags cannot establish that its contents are public.
enum Privacy { UNKNOWN, PUBLIC, PRIVATE };
static enum Privacy privacy(CFTypeRef object, int require_flag) {
    if (!IS(object, Dictionary)) return UNKNOWN;
    int malformed = 0;
    CFStringRef keys[] = {CFSTR("IsPrivate"), CFSTR("IsPrivateWindow"), CFSTR("PrivateBrowsingEnabled"),
        CFSTR("IsPrivateBrowsing"), CFSTR("IsPrivateBrowsingEnabled"), CFSTR("PrivateBrowsing"), CFSTR("isPrivate")};
    for (size_t i = 0; i < sizeof keys / sizeof *keys; i++) {
        CFTypeRef flag = field(object, keys[i]);
        if (!flag) continue;
        if (flag == kCFBooleanTrue) return PRIVATE;
        if (flag != kCFBooleanFalse) malformed = 1;
        require_flag = 0;
    }
    return require_flag || malformed ? UNKNOWN : PUBLIC;
}

static int windows(List *list) {
    CFTypeRef all = GET(list->root, "SessionWindows");
    if (!IS(all, Array) || CFArrayGetCount(all) > 1024) return DAMAGED;
    enum Privacy root = privacy(list->root, 0);
    if (root == PRIVATE) return 0;
    uint64_t number = 0;
    for (CFIndex i = 0; i < CFArrayGetCount(all); i++) {
        CFTypeRef window = CFArrayGetValueAtIndex(all, i);
        enum Privacy state = privacy(window, 1);
        if (state == PRIVATE) continue;
        CFTypeRef tabs = GET(window, "TabStates");
        if (!IS(tabs, Array)) return DAMAGED;
        for (CFIndex j = 0; j < CFArrayGetCount(tabs); j++) {
            if (++list->visited > 50000) return DAMAGED;
            CFTypeRef tab = CFArrayGetValueAtIndex(tabs, j);
            enum Privacy page = privacy(tab, 0);
            if (page == PRIVATE) continue;
            if (root == UNKNOWN || state == UNKNOWN || page == UNKNOWN) {
                // Count a skipped page without ever requesting its address or title.
                list->entries[list->count++] = (Entry){.address = CFSTR("")};
                continue;
            }
            CFTypeRef title = GET(tab, "TITLE"), url = GET(tab, "TabURL");
            list->entries[list->count++] = (Entry){title ? title : GET(tab, "TabTitle"), url ? url : CFSTR(""), number, 0, 0};
        }
        if (state == PUBLIC) number++;
    }
    return 0;
}

void bloodia_plist_close(List *list) {
    if (list->root) CFRelease(list->root);
    free(list);
}

int bloodia_plist(const uint8_t *bytes, size_t n, int tabs, List **out) {
    if (!valid_plist(bytes, n)) return DAMAGED;
    List *list = calloc(1, sizeof *list);
    if (!list) return NO_COPY;
    list->left = 64u << 20;
    CFDataRef data = CFDataCreate(NULL, bytes, n);
    if (!data) { free(list); return NO_COPY; }
    CFPropertyListFormat format;
    list->root = CFPropertyListCreateWithData(NULL, data, kCFPropertyListImmutable, &format, NULL);
    CFRelease(data);
    if (!IS(list->root, Dictionary) || format != kCFPropertyListBinaryFormat_v1_0 ||
        (tabs ? windows(list) : bookmarks(list, GET(list->root, "Children"), 0, 0, 1))) {
        bloodia_plist_close(list);
        return DAMAGED;
    }
    *out = list;
    return (int)list->count;
}

static int text(CFTypeRef s, uint8_t *buf, uint64_t *length) {
    if (!s) { *length = 0; return 1; }
    if (!IS(s, String)) return 0;
    CFIndex n = CFStringGetLength(s), used = 0;
    if (n > 65536 || CFStringGetBytes(s, CFRangeMake(0, n), kCFStringEncodingUTF8, 0, false,
                                    buf, 65536, &used) != n || memchr(buf, 0, used)) return 0;
    *length = used;
    return 1;
}

int bloodia_plist_entry(List *list, uint64_t i, PlistInfo *info, uint8_t *buf, size_t size) {
    if (i >= list->count || size < 131072) return DAMAGED;
    Entry e = list->entries[i];
    *info = (PlistInfo){e.position, e.bar, e.added, 0, 0};
    if (!text(e.title, buf, &info->title) || !text(e.address, buf + info->title, &info->address) ||
        (e.address && !info->address) || info->title + info->address > list->left) return 0;
    list->left -= info->title + info->address;
    return 1;
}
#else
// The app offers these two files only on macOS.
int bloodia_plist(const uint8_t *bytes, size_t n, int tabs, void **out) {
    (void)bytes; (void)n; (void)tabs; (void)out;
    return DAMAGED;
}
int bloodia_plist_entry(void *list, uint64_t i, PlistInfo *info, uint8_t *buf, size_t size) {
    (void)list; (void)i; (void)info; (void)buf; (void)size;
    return DAMAGED;
}
void bloodia_plist_close(void *list) { (void)list; }
#endif
