// A database read whole into one buffer, for files that can hold a password as it is. table.c reads from this buffer and makes
// no copies, nothing of it goes to disk again, and all of it is wiped in the end.
#define _DEFAULT_SOURCE
#define __STDC_WANT_LIB_EXT1__ 1
#include "profile.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

// Logins of a lifetime are a few megabytes.
#define IMAGE_LIMIT (UINT64_C(64) << 20)
enum { WAL_HEAD = 32, FRAME_HEAD = 24 };

void wipe(void *bytes, size_t size) {
#ifdef __APPLE__
    if (size) memset_s(bytes, size, 0, size);
#else
    explicit_bzero(bytes, size);
#endif
}

void image_drop(Image *m) {
    if (m->bytes) wipe(m->bytes, m->size);
    free(m->bytes);
    *m = (Image){0};
}

// Which file it was, and when it changed last.
typedef struct { dev_t device; ino_t file; struct timespec written, touched; } Mark;

static int open_file(const char *profile, const char *name, const char *suffix, uint64_t *size, Mark *mark) {
    char path[4096];
    if (snprintf(path, sizeof path, "%s%s", name, suffix) >= (int)sizeof path) return DAMAGED;
    int fd = bloodia_source(profile, path, IMAGE_LIMIT, size);
    struct stat st;
    if (fd < 0) return fd;
    if (fstat(fd, &st)) {
        bloodia_done(fd);
        return DAMAGED;
    }
#ifdef __APPLE__
    *mark = (Mark){st.st_dev, st.st_ino, st.st_mtimespec, st.st_ctimespec};
#else
    *mark = (Mark){st.st_dev, st.st_ino, st.st_mtim, st.st_ctim};
#endif
    return fd;
}

static int load(Image *m, const char *profile, const char *name, const char *suffix, Mark *mark) {
    uint64_t size;
    int fd = open_file(profile, name, suffix, &size, mark);
    if (fd < 0) return fd;
    int status = 0;
    if (size) {
        m->bytes = malloc(size);
        m->size = size;
        status = m->bytes ? bloodia_read(fd, m->bytes, size) : NO_COPY;
        if (!m->bytes) m->size = 0;
    }
    bloodia_done(fd);
    if (status) image_drop(m);
    return status;
}

static int same_time(struct timespec a, struct timespec b) { return a.tv_sec == b.tv_sec && a.tv_nsec == b.tv_nsec; }

// Reads the file once more. LOCKED when it is not the same as before to the last byte: two changes can follow each other so
// closely that the time does not tell them apart.
static int still(const Image *m, const char *profile, const char *name, const char *suffix, const Mark *mark) {
    uint64_t size;
    Mark now;
    int fd = open_file(profile, name, suffix, &size, &now);
    if (fd < 0) return fd;
    int same = size == m->size && now.device == mark->device && now.file == mark->file && same_time(now.written, mark->written) &&
        same_time(now.touched, mark->touched);
    uint8_t block[65536];
    for (size_t at = 0; same && at < m->size;) {
        size_t n = m->size - at < sizeof block ? m->size - at : sizeof block;
        ssize_t got = read(fd, block, n);
        same = got > 0 && !memcmp(m->bytes + at, block, (size_t)got);
        at += got > 0 ? (size_t)got : 0;
    }
    wipe(block, sizeof block);
    bloodia_done(fd);
    return same ? 0 : LOCKED;
}

static uint32_t word(const uint8_t *p) { return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }

// A journal with something in it: the browser is writing, or it ended in the middle of that. What it says is not in the file
// yet or not any more, and only the browser itself puts that right.
static int in_use(const char *profile, const char *name) {
    static const uint8_t magic[8] = {0xd9, 0xd5, 0x05, 0xf9, 0x20, 0xa1, 0x63, 0xd7};
    Image journal = {0};
    Mark mark;
    int status = load(&journal, profile, name, "-journal", &mark);
    int busy = !status && journal.size >= sizeof magic && !memcmp(journal.bytes, magic, sizeof magic);
    image_drop(&journal);
    return status && status != MISSING ? status : busy ? LOCKED : 0;
}

// Takes the sizes from the header, once they are ones that a file can have.
static int read_header(Image *m) {
    if (m->size < 512 || memcmp(m->bytes, "SQLite format 3", 16)) return DAMAGED;
    size_t page = (size_t)m->bytes[16] << 8 | m->bytes[17];
    if (page == 1) page = 65536;
    if (page < 512 || page & (page - 1) || m->size % page || page - m->bytes[20] < 480) return DAMAGED;
    m->page = page;
    m->usable = page - m->bytes[20];
    return 0;
}

static void add_up(const uint8_t *p, size_t size, int big, uint32_t sum[2]) {
    for (size_t i = 0; i + 8 <= size; i += 8) {
        uint32_t a = word(p + i), b = word(p + i + 4);
        sum[0] += (big ? a : __builtin_bswap32(a)) + sum[1];
        sum[1] += (big ? b : __builtin_bswap32(b)) + sum[0];
    }
}

// Puts the pages of the write-ahead log in, up to the last change that is whole. The first pass finds that one.
static int merge(Image *m, const Image *wal) {
    size_t page = m->page;
    if (wal->size < WAL_HEAD) return 0;
    const uint8_t *w = wal->bytes;
    int big = word(w) == 0x377f0683;
    uint32_t sum[2] = {0, 0};
    add_up(w, 24, big, sum);
    if ((!big && word(w) != 0x377f0682) || word(w + 8) != page || sum[0] != word(w + 24) || sum[1] != word(w + 28)) return 0;
    size_t end = 0, count = 0;
    for (size_t at = WAL_HEAD; at + FRAME_HEAD + page <= wal->size && !memcmp(w + at + 8, w + 16, 8); at += FRAME_HEAD + page) {
        add_up(w + at, 8, big, sum);
        add_up(w + at + FRAME_HEAD, page, big, sum);
        if (sum[0] != word(w + at + 16) || sum[1] != word(w + at + 20) || !word(w + at)) break;
        if (word(w + at + 4)) {
            count = word(w + at + 4);
            end = at + FRAME_HEAD + page;
        }
    }
    if (!end) return 0;
    if (count > IMAGE_LIMIT / page) return DAMAGED;
    uint8_t *merged = calloc(count, page);
    if (!merged) return NO_COPY;
    size_t size = count * page;
    memcpy(merged, m->bytes, m->size < size ? m->size : size);
    for (size_t at = WAL_HEAD; at < end; at += FRAME_HEAD + page) {
        size_t number = word(w + at);
        if (number <= count) memcpy(merged + (number - 1) * page, w + at + FRAME_HEAD, page);
    }
    image_drop(m);
    *m = (Image){merged, size, 0, 0};
    // The log can have another header in it, which nobody has looked at yet. No change that is only logged gives a file other pages.
    int status = read_header(m);
    return status ? status : m->page == page ? 0 : DAMAGED;
}

// Reads the file and then its log, and after that both again. So there was a moment, between the two rounds, at which both were as
// they are here. No change was half done then, for that shows in the journal, which is looked at in just that moment.
static int read_both(Image *m, Image *wal, const char *profile, const char *name) {
    Mark main_mark, wal_mark;
    int status = load(m, profile, name, "", &main_mark);
    if (status) return status;
    if (!m->bytes) return DAMAGED;
    int no_wal = (status = load(wal, profile, name, "-wal", &wal_mark)) == MISSING;
    if ((status && !no_wal) || (status = in_use(profile, name)) || (status = still(m, profile, name, "", &main_mark))) return status;
    status = still(wal, profile, name, "-wal", &wal_mark);
    return no_wal ? status == MISSING ? 0 : LOCKED : status;
}

int image_load(Image *m, const char *profile, const char *name) {
    Image wal = {0};
    *m = (Image){0};
    int status = read_both(m, &wal, profile, name);
    // One that got another length while it was read, or went away, changes as well.
    if (status == CHANGED || (status == MISSING && m->bytes)) status = LOCKED;
    if (!status) status = read_header(m);
    if (!status) status = merge(m, &wal);
    image_drop(&wal);
    if (status) {
        image_drop(m);
        return status;
    }
    // It has no log of its own any more.
    m->bytes[18] = m->bytes[19] = 1;
    return 0;
}
