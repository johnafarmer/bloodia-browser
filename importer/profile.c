#include "profile.h"
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <unistd.h>

#define INPUT (O_RDONLY | O_CLOEXEC | O_NOFOLLOW | O_NONBLOCK | O_NOCTTY)
#define DATABASE_LIMIT (UINT64_C(2) << 30)

int profile_error(void) {
    if (errno == ENOENT) return MISSING;
    return errno == EACCES || errno == EPERM ? REFUSED : DAMAGED;
}

// Only the trusted profile root may have links on the way to it. Resolve once
// per operation, before any relative names, sidecars or second copy.
int bloodia_resolve(const char *profile, uint8_t *out, size_t cap) {
    char path[PATH_MAX];
    if (*profile != '/' || strlen(profile) >= PATH_MAX) return DAMAGED;
    if (!realpath(profile, path)) return profile_error();
    size_t n = strlen(path);
    if (n > cap) return DAMAGED;
    memcpy(out, path, n);
    return (int)n;
}

// Never check a path and then reopen it. Each step starts at the last open directory.
static int descend(int fd, const char *path, int flags) {
    if (fd < 0) return fd;
    for (;;) {
        const char *slash = strchr(path, '/');
        size_t n = slash ? (size_t)(slash - path) : strlen(path);
        if (!n || n > NAME_MAX || (n == 1 && path[0] == '.') || (n == 2 && !memcmp(path, "..", 2))) {
            close(fd);
            return DAMAGED;
        }
        char part[NAME_MAX + 1];
        memcpy(part, path, n);
        part[n] = 0;
        int next = openat(fd, part, INPUT | (slash ? O_DIRECTORY : flags));
        int code = next < 0 ? profile_error() : next;
        close(fd);
        if (next < 0 || !slash) return code;
        fd = next;
        path = slash + 1;
    }
}

int profile_dir(const char *path) {
    if (path[0] != '/' || strlen(path) >= PATH_MAX) return DAMAGED;
    int fd = open("/", INPUT | O_DIRECTORY);
    if (fd < 0) return profile_error();
    return descend(fd, path + 1, O_DIRECTORY);
}

int bloodia_source(const char *profile, const char *name, uint64_t limit, uint64_t *size) {
    if (strlen(name) >= PATH_MAX) return DAMAGED;
    int fd = descend(profile_dir(profile), name, 0);
    if (fd < 0) return fd;
    struct stat st;
    if (fstat(fd, &st) || !S_ISREG(st.st_mode) || st.st_uid != geteuid() ||
        st.st_nlink != 1 || (uint64_t)st.st_size > limit) {
        close(fd);
        return DAMAGED;
    }
    *size = st.st_size;
    return fd;
}

void bloodia_done(int fd) { close(fd); }

// Read exactly the original length. An append cannot keep us here or exceed the budget.
static int transfer(int fd, uint8_t *bytes, uint64_t left, int out) {
    uint64_t expected = left;
    uint8_t block[65536];
    while (left) {
        size_t n = left < sizeof block ? (size_t)left : sizeof block;
        ssize_t got = read(fd, bytes ? bytes : block, n);
        if (got <= 0) return got ? DAMAGED : CHANGED;
        if (bytes) bytes += got;
        else if (write(out, block, got) != got) return NO_COPY;
        left -= got;
    }
    struct stat st;
    if (fstat(fd, &st)) return DAMAGED;
    return (uint64_t)st.st_size == expected ? 0 : CHANGED;
}

int bloodia_read(int fd, uint8_t *bytes, size_t size) {
    return transfer(fd, bytes, size, -1);
}

static int clear_copy(Snapshot *s) {
    const char *files[] = { COPY_FILE, COPY_FILE "-wal", COPY_FILE "-journal", COPY_FILE "-shm" };
    int result = 0;
    for (size_t i = 0; i < sizeof files / sizeof *files; ++i)
        if (unlinkat(s->dir, files[i], 0) && errno != ENOENT) result = NO_COPY;
    close(s->dir);
    s->dir = -1;
    if (unlinkat(s->root, COPY_DIR, AT_REMOVEDIR)) result = NO_COPY;
    return result;
}

void discard(Snapshot *s) {
    if (s->dir >= 0) clear_copy(s);
    if (s->root >= 0) close(s->root);
    s->root = -1;
}

static int clean(Snapshot *s) {
    struct stat st;
    if (s->root < 0 || fstat(s->root, &st) || st.st_uid != geteuid() ||
        (st.st_mode & 0022) || flock(s->root, LOCK_EX | LOCK_NB)) return NO_COPY;
    // Remove a previous run's files only under the reserved name, never recursively.
    s->dir = openat(s->root, COPY_DIR, INPUT | O_DIRECTORY);
    if (s->dir >= 0) return clear_copy(s);
    return errno == ENOENT ? 0 : NO_COPY;
}

int bloodia_clear_import(const char *root) {
    Snapshot s = {profile_dir(root), -1};
    int status = clean(&s);
    discard(&s);
    return status;
}

static int prepare(Snapshot *s) {
    if (clean(s)) return NO_COPY;
    if (mkdirat(s->root, COPY_DIR, 0700)) return NO_COPY;
    s->dir = openat(s->root, COPY_DIR, INPUT | O_DIRECTORY);
    return s->dir < 0 ? NO_COPY : 0;
}

static int copy_one(Snapshot *s, const char *profile, const char *name, const char *suffix) {
    char source[PATH_MAX], dest[32];
    if (snprintf(source, sizeof source, "%s%s", name, suffix) >= (int)sizeof source) return DAMAGED;
    snprintf(dest, sizeof dest, "%s%s", COPY_FILE, suffix);
    uint64_t size;
    int fd = bloodia_source(profile, source, DATABASE_LIMIT, &size);
    if (fd < 0) return fd == MISSING && *suffix ? 0 : fd;
    int out = openat(s->dir, dest, O_CREAT | O_EXCL | O_WRONLY | O_CLOEXEC, 0600);
    int status = out < 0 ? NO_COPY : transfer(fd, NULL, size, out);
    if (out >= 0 && close(out)) status = NO_COPY;
    close(fd);
    return status;
}

int snapshot(Snapshot *s, const char *root, const char *profile, const char *name) {
    *s = (Snapshot){profile_dir(root), -1};
    size_t n = strlen(profile);
    if (!strncmp(root, profile, n) && (!root[n] || root[n] == '/')) {
        discard(s);
        return NO_COPY;
    }
    int status = prepare(s);
    if (!status) status = copy_one(s, profile, name, "");
    if (!status) status = copy_one(s, profile, name, "-wal");
    if (!status) status = copy_one(s, profile, name, "-journal");
    if (status) discard(s);
    return status;
}
