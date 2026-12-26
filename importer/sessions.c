#include "profile.h"
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#define LOCKED (-5)
#define KEEP 8

typedef struct { char name[80]; struct timespec time; } Candidate;

static int digits(const char *s) {
    return *s && strlen(s) <= 19 && strspn(s, "0123456789") == strlen(s);
}

// Backups can have the same timestamp as the session that replaced them.
static int priority(const char *name) {
    if (!strcmp(name, "sessionstore.jsonlz4")) return 4;
    if (!strcmp(name, "sessionstore-backups/recovery.jsonlz4")) return 3;
    if (!strcmp(name, "sessionstore-backups/recovery.baklz4")) return 2;
    if (!strcmp(name, "sessionstore-backups/previous.jsonlz4")) return 1;
    return 0;
}

// Chromium names carry a decimal timestamp. Firefox rotates a few fixed names.
static int newer(Candidate a, Candidate b, int firefox) {
    if (firefox) {
        if (a.time.tv_sec != b.time.tv_sec) return a.time.tv_sec > b.time.tv_sec;
        if (a.time.tv_nsec != b.time.tv_nsec) return a.time.tv_nsec > b.time.tv_nsec;
        return priority(a.name) > priority(b.name);
    }
    size_t x = strlen(a.name), y = strlen(b.name);
    return x == y ? strcmp(a.name, b.name) > 0 : x > y;
}

static int consider(Candidate *files, int dir, const char *prefix, const char *name, int firefox) {
    struct stat st;
    if (fstatat(dir, name, &st, AT_SYMLINK_NOFOLLOW)) return profile_error();
    if (!S_ISREG(st.st_mode)) return DAMAGED;
    Candidate c = {0};
    snprintf(c.name, sizeof c.name, "%s%s", prefix, name);
#ifdef __APPLE__
    c.time = st.st_mtimespec;
#else
    c.time = st.st_mtim;
#endif
    for (int i = 0; i < KEEP; ++i) {
        if (!files[i].name[0] || newer(c, files[i], firefox)) {
            memmove(files+i+1, files+i, (KEEP-i-1)*sizeof c);
            files[i] = c;
            break;
        }
    }
    return 0;
}

static int scan(int root, const char *folder, Candidate *files, int firefox) {
    int fd = openat(root, folder, O_RDONLY | O_NOFOLLOW | O_DIRECTORY | O_CLOEXEC);
    if (fd < 0) return profile_error();
    DIR *dir = fdopendir(fd);
    if (!dir) { close(fd); return DAMAGED; }
    int result = MISSING;
    for (int i = 0; ; ++i) {
        errno = 0;
        struct dirent *entry = readdir(dir);
        if (!entry) { if (errno) result = profile_error(); break; }
        if (i == 4096) { result = DAMAGED; break; }
        const char *name = entry->d_name;
        if (firefox) {
            if (strcmp(name, "recovery.jsonlz4") && strcmp(name, "previous.jsonlz4") &&
                strcmp(name, "recovery.baklz4") &&
                (strncmp(name, "upgrade.jsonlz4-", 16) || !digits(name+16))) continue;
        } else if (strncmp(name, "Session_", 8) || !digits(name+8)) continue;
        if (!files) { result = LOCKED; break; }
        int rc = consider(files, fd, firefox ? "sessionstore-backups/" : "Sessions/", name, firefox);
        if (rc < 0 && rc != MISSING) result = rc;
    }
    closedir(dir);
    return result;
}

int bloodia_sessions(const char *profile, int firefox, uint8_t *out, size_t size) {
    int root = profile_dir(profile);
    if (root < 0) return root;
    Candidate files[KEEP] = {0};
    int error = scan(root, firefox ? "sessionstore-backups" : "Sessions", files, firefox);
    if (firefox) {
        int rc = consider(files, root, "", "sessionstore.jsonlz4", 1);
        if (rc < 0 && rc != MISSING) error = rc;
    } else if (!files[0].name[0] && error == MISSING) {
        error = scan(root, "Sessions_Encrypted", NULL, 0);
    }
    close(root);
    size_t used = 0;
    for (int i = 0; i < KEEP && files[i].name[0]; ++i) {
        size_t n = strlen(files[i].name);
        if (used + n + 1 > size) return DAMAGED;
        memcpy(out + used, files[i].name, n);
        used += n;
        out[used++] = '\n';
    }
    return used ? (int)used : error;
}
