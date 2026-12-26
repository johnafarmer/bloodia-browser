// Files that are made to mislead, or that change while they are read. This has its own copy of the readers, so that it can step in
// between two reads.
#include <fcntl.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <unistd.h>
static void (*meanwhile)(void);
static int wait_for;

// Has something else happen after so many reads.
static ssize_t slow_read(int fd, void *bytes, size_t size) {
    ssize_t n = read(fd, bytes, size);
    if (meanwhile && !--wait_for) {
        void (*now)(void) = meanwhile;
        meanwhile = NULL;
        now();
    }
    return n;
}
#define read slow_read
#include "profile.c"
#include "image.c"
#undef read
#define word table_word
#include "table.c"
#undef word
#include <assert.h>
#include <sqlite3.h>
#include <sys/wait.h>

enum { LONG = 200000, BIG = 16384 };
static char profile[PATH_MAX], path[PATH_MAX + 32];
static int bad;

static const char *file(const char *end) {
    snprintf(path, sizeof path, "%s/Login Data%s", profile, end);
    return path;
}

static void remove_files(void) {
    const char *ends[] = {"", "-wal", "-shm", "-journal"};
    for (int i = 0; i < 4; i++) unlink(file(ends[i]));
}

// Runs in a process that ends without closing, so that a log stays beside the file.
static void run(const char *sql) {
    pid_t child = fork();
    assert(child >= 0);
    if (!child) {
        sqlite3 *db;
        char *why = NULL;
        if (sqlite3_open(file(""), &db) || sqlite3_exec(db, sql, NULL, NULL, &why)) fprintf(stderr, "%s\n", why ? why : "no file"), _exit(1);
        _exit(0);
    }
    int status;
    assert(waitpid(child, &status, 0) == child && !status);
}

#define TABLE "CREATE TABLE logins(signon_realm,username_value,password_value BLOB,date_created INTEGER,blacklisted_by_user INTEGER);"
#define WAL "PRAGMA journal_mode=WAL;PRAGMA wal_autocheckpoint=0;"

static uint8_t *slurp(const char *name, size_t *size) {
    int fd = open(name, O_RDONLY);
    struct stat st;
    assert(fd >= 0 && !fstat(fd, &st));
    uint8_t *bytes = malloc((size_t)st.st_size);
    assert(bytes && read(fd, bytes, (size_t)st.st_size) == st.st_size && !close(fd));
    *size = (size_t)st.st_size;
    return bytes;
}

static void spill(const char *name, const uint8_t *bytes, size_t size) {
    int fd = open(name, O_WRONLY);
    assert(fd >= 0 && write(fd, bytes, size) == (ssize_t)size && !close(fd));
}

// Opens the file and closes it again. A process of its own shows a crash.
static int opens(void) {
    pid_t child = fork();
    assert(child >= 0);
    if (!child) {
        Table *t;
        int status = table_open(profile, CHROMIUM_LOGINS, &t);
        if (!status) table_close(t);
        _exit(-status);
    }
    int status;
    assert(waitpid(child, &status, 0) == child);
    return WIFEXITED(status) ? -WEXITSTATUS(status) : 1;
}

static void expect(const char *what, int got, int want) {
    fprintf(stderr, "%s: %s\n", what, got == want ? "ok" : "WRONG");
    bad += got != want;
}

// A log whose sums are right, with another header for the file in it.
static void other_header(const char *what, int page, int reserved) {
    run(WAL TABLE "INSERT INTO logins VALUES('https://a.test/','u',X'763130',1,0)");
    size_t size, block = 4096;
    uint8_t *log = slurp(file("-wal"), &size);
    int big = word(log) == 0x377f0683;
    uint32_t sum[2] = {0, 0};
    add_up(log, 24, big, sum);
    for (size_t at = WAL_HEAD; at + FRAME_HEAD + block <= size; at += FRAME_HEAD + block) {
        uint8_t *head = log + at + FRAME_HEAD;
        if (word(log + at) == 1) head[16] = (uint8_t)(page >> 8), head[17] = (uint8_t)page, head[20] = (uint8_t)reserved;
        add_up(log + at, 8, big, sum);
        add_up(head, block, big, sum);
        for (int i = 0; i < 8; i++) log[at + 16 + i] = (uint8_t)(sum[i / 4] >> (24 - i % 4 * 8));
    }
    spill(file("-wal"), log, size);
    free(log);
    expect(what, opens(), page == 4096 && reserved < 200 ? 0 : DAMAGED);
    remove_files();
}

static void change_all(void) {
    struct stat st;
    assert(!stat(file(""), &st));
    run("UPDATE logins SET password_value=CAST(replace(hex(zeroblob(8192)),'0','b') AS BLOB)");
    // Not even the time gives it away.
    struct timeval times[2] = {{st.st_atime, 0}, {st.st_mtime, 0}};
    assert(!utimes(file(""), times));
}

static void start_log_again(void) { run(WAL "PRAGMA wal_checkpoint(RESTART);UPDATE logins SET password_value=CAST(replace(hex(zeroblob(8192)),'0','c') AS BLOB)"); }

// Reads while it changes. Whatever comes out has to be a password that was there.
static void race(const char *what, void (*change)(void), int reads) {
    Table *t;
    meanwhile = change;
    wait_for = reads;
    int status = table_open(profile, CHROMIUM_LOGINS, &t), mixed = 0, stepped_in = !meanwhile;
    meanwhile = NULL;
    while (!status && table_next(t) == 1) {
        uint8_t word[BIG];
        assert(table_bytes(t, 2, 0, word, sizeof word) == BIG);
        for (int i = 1; i < BIG; i++) mixed |= word[i] != word[0];
    }
    if (!status) table_close(t);
    fprintf(stderr, "(%s after %d) ", status == LOCKED ? "in use" : status ? "refused" : mixed ? "mixed" : "read", reads);
    // The last counts are beyond the end.
    expect(what, (stepped_in || reads > 4) && (status == LOCKED || (!status && !mixed)), 1);
}

#define LOGINS_OF_A "WITH RECURSIVE n(i) AS (VALUES(1) UNION ALL SELECT i+1 FROM n WHERE i<12) INSERT INTO logins " \
    "SELECT 'https://'||i||'.test/','u',CAST(replace(hex(zeroblob(8192)),'0','a') AS BLOB),i,0 FROM n;"

int main(void) {
    char dir[] = "/tmp/image.XXXXXX";
    assert(mkdtemp(dir) && realpath(dir, profile));
    other_header("the same header in the log", 4096, 0);
    other_header("no page size in the log", 0, 0);
    other_header("small pages in the log", 128, 255);
    other_header("other pages in the log", 512, 0);
    other_header("nearly no room on a page in the log", 512, 255);
    for (int reads = 1; reads <= 10; reads++) {
        run(TABLE LOGINS_OF_A);
        race("a change while it is read", change_all, reads);
        remove_files();
        run(WAL TABLE LOGINS_OF_A);
        run(WAL "UPDATE logins SET password_value=CAST(replace(hex(zeroblob(8192)),'0','b') AS BLOB)");
        race("a log begun again while it is read", start_log_again, reads);
        remove_files();
    }
    // One login, named by the page five thousand times.
    run("PRAGMA page_size=65536;" TABLE "INSERT INTO logins VALUES('https://a.test/','u',zeroblob(16384),1,0)");
    size_t size;
    uint8_t *all = slurp(file(""), &size), *page = all + 65536;
    expect("a page that names a login once", opens(), 0);
    page[3] = 5000 >> 8, page[4] = 5000 & 255;
    for (int i = 1; i < 5000; i++) page[8 + 2 * i] = page[8], page[9 + 2 * i] = page[9];
    spill(file(""), all, size);
    free(all);
    expect("a page that names it again and again", opens(), DAMAGED);
    remove_files();
    assert(!rmdir(profile));
    return bad;
}
