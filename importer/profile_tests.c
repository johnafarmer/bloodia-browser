#include <assert.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

static enum { NORMAL, FULL, GROW, SHRINK, SWAP } during_copy;

static ssize_t test_write(int fd, const void *buf, size_t size) {
    if (during_copy == FULL) { errno = ENOSPC; return -1; }
    if (during_copy == GROW) {
        int f = open("source/db", O_WRONLY | O_APPEND);
        assert(f >= 0 && write(f, "x", 1) == 1 && !close(f));
    }
    if (during_copy == SHRINK) assert(!truncate("source/db", 4));
    if (during_copy == SWAP) {
        assert(!rename("source/db", "source/old"));
        assert(!symlink("../other", "source/db"));
    }
    during_copy = NORMAL;
    return write(fd, buf, size);
}

#define write test_write
#include "profile.c"
#undef write
#include "sessions.c"

static void make(const char *path) {
    int fd = open(path, O_CREAT | O_WRONLY | O_EXCL, 0600);
    assert(fd >= 0 && write(fd, "test", 4) == 4 && !close(fd));
}

static int mode(const char *path) {
    struct stat st;
    assert(!stat(path, &st));
    return st.st_mode & 0777;
}

int main(void) {
    char dir[] = "/tmp/copy.XXXXXX", root[PATH_MAX], profile[PATH_MAX];
    assert(mkdtemp(dir) && !chdir(dir) && realpath(".", root));
    assert(!mkdir("source", 0700) && realpath("source", profile));
    Snapshot s;
    assert(!mkdir("source/sessionstore-backups", 0700));
    const char *backup = "source/sessionstore-backups/recovery.baklz4";
    const char *current = "source/sessionstore-backups/recovery.jsonlz4";
    make(backup);
    make(current);
    struct timespec same[2] = {{1234, 0}, {1234, 0}};
    assert(!utimensat(AT_FDCWD, backup, same, 0) && !utimensat(AT_FDCWD, current, same, 0));
    uint8_t names[640] = {0};
    assert(bloodia_sessions(profile, 1, names, sizeof names) > 0);
    assert(!strcmp((char *)names, "sessionstore-backups/recovery.jsonlz4\nsessionstore-backups/recovery.baklz4\n"));
    assert(!unlink(backup) && !unlink(current) && !rmdir("source/sessionstore-backups"));
    assert(snapshot(&s, profile, profile, "db") == NO_COPY);
    assert(snapshot(&s, root, profile, "db") == MISSING);
    make("source/db");
    make("source/db-wal");
    make("source/db-journal");
    assert(!snapshot(&s, root, profile, "db"));
    assert(mode(COPY_DIR) == 0700 && mode(COPY_DIR "/data") == 0600);
    assert(mode(COPY_DIR "/data-wal") == 0600 && mode(COPY_DIR "/data-journal") == 0600);
    Snapshot second;
    assert(snapshot(&second, root, profile, "db") == NO_COPY);
    // Simulate exit without cleanup, including the shared memory file made by SQLite.
    make(COPY_DIR "/data-shm");
    close(s.dir);
    close(s.root);
    assert(!bloodia_clear_import(root) && access(COPY_DIR, F_OK));
    assert(!snapshot(&s, root, profile, "db"));
    assert(access(COPY_DIR "/data-shm", F_OK));
    discard(&s);

    during_copy = FULL;
    assert(snapshot(&s, root, profile, "db") == NO_COPY && access(COPY_DIR, F_OK));
    during_copy = GROW;
    assert(snapshot(&s, root, profile, "db") == CHANGED && access(COPY_DIR, F_OK));
    during_copy = SHRINK;
    assert(snapshot(&s, root, profile, "db") == CHANGED && access(COPY_DIR, F_OK));
    make("other");
    during_copy = SWAP;
    assert(!snapshot(&s, root, profile, "db"));
    struct stat st;
    assert(!stat(COPY_DIR "/data", &st) && st.st_size == 4);
    discard(&s);
    assert(snapshot(&s, root, profile, "db") == DAMAGED);
    assert(!unlink("source/db") && !rename("source/old", "source/db"));
    assert(!unlink("source/db-wal") && !symlink("../other", "source/db-wal"));
    assert(snapshot(&s, root, profile, "db") == DAMAGED && access(COPY_DIR, F_OK));
    // Resolve the link above the profile, then swap the profile itself.
    char alias[PATH_MAX+32], path[PATH_MAX+1] = {0};
    assert(!symlink(".", "config"));
    snprintf(alias, sizeof alias, "%s/config/source", root);
    assert(bloodia_resolve(alias, (uint8_t *)path, PATH_MAX) > 0 && !strcmp(path, profile));
    assert(!rename("source", "saved") && !symlink("saved", "source"));
    assert(profile_dir(path) == DAMAGED);
    assert(!unlink("source") && !rename("saved", "source") && !unlink("config"));
    assert(!symlink("..", "source/escape") && !mkfifo("source/pipe", 0600));
    uint64_t size;
    assert(bloodia_source(profile, "escape/other", 10, &size) == DAMAGED);
    assert(bloodia_source(profile, "pipe", 10, &size) == DAMAGED);
    assert(!unlink("source/pipe") && !unlink("source/escape") && !unlink("other"));
    assert(!unlink("source/db") && !unlink("source/db-journal") && !unlink("source/db-wal"));
    assert(!rmdir("source") && !chdir("/") && !rmdir(dir));
}
