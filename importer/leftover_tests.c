// A password that another browser never locked must not stay behind in memory once its file is closed. This program holds none
// itself: another process writes the files, and the word to look for is put together where it is compared.
#include "sqlite.c"
#include <assert.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

enum { WORD = 24, READ = STATEMENTS + CHROMIUM_LOGINS, COUNT = STATEMENTS + COUNT_CHROMIUM_LOGINS };

// The word, with each byte one too high.
static const char mixed[WORD + 1] = "nbef.vq.xpse.ofwfs.mpdlf";

// The first half does not count: memory that is freed gets other bytes at its beginning.
static int is_word(const uint8_t *p) {
    for (int i = WORD / 2; i < WORD; i++) if (p[i] != (uint8_t)(mixed[i] - 1)) return 0;
    return 1;
}

// All of this process that can be written. Linux alone lets it look.
static size_t in_memory(void) {
    size_t n = 0;
#ifdef __linux__
    FILE *maps = fopen("/proc/self/maps", "r");
    assert(maps);
    char line[512];
    while (fgets(line, sizeof line, maps)) {
        unsigned long from, to;
        char mode[5];
        if (sscanf(line, "%lx-%lx %4s", &from, &to, mode) != 3 || mode[0] != 'r' || mode[1] != 'w') continue;
        for (const uint8_t *p = (const uint8_t *)from; p + WORD <= (const uint8_t *)to; p++) n += is_word(p);
    }
    fclose(maps);
#endif
    return n;
}

static char root[PATH_MAX], profile[PATH_MAX], path[PATH_MAX + 32];

static const char *file(const char *end) {
    snprintf(path, sizeof path, "%s/Login Data%s", profile, end);
    return path;
}

static void remove_files(void) {
    const char *ends[] = {"", "-wal", "-shm", "-journal"};
    for (int i = 0; i < 4; i++) unlink(file(ends[i]));
}

static void run(sqlite3 *db, const char *sql) { assert(!sqlite3_exec(db, sql, NULL, NULL, NULL)); }

// Each is written in a process of its own, which ends without closing, so that the files stay as they are.
#define ELSEWHERE(code) do { \
        pid_t child = fork(); \
        assert(child >= 0); \
        if (!child) { code _exit(0); } \
        int status; \
        assert(waitpid(child, &status, 0) == child && status == 0); \
    } while (0)

#define TABLE "CREATE TABLE logins(signon_realm,username_value,password_value BLOB,blacklisted_by_user INTEGER,date_created INTEGER);"

static void make_word(char *word) { for (int i = 0; i <= WORD; i++) word[i] = i < WORD ? mixed[i] - 1 : 0; }

static void many(sqlite3 *db, int rows) {
    char word[WORD + 1], sql[1024];
    make_word(word);
    run(db, "BEGIN");
    for (int i = 0; i < rows; i++) {
        // Short ones, and some that do not fit on a page, a few of them by far. One is of the wrong kind, and is skipped.
        snprintf(sql, sizeof sql, "INSERT INTO logins VALUES('https://%d.test/','u',%s('%s')%s,0,%d)", i, i == 7 ? "(" : "CAST(", word,
            i == 7 ? ")" : i % 9 ? " AS BLOB)" : i % 2 ? "||hex(zeroblob(1500)) AS BLOB)" : "||hex(zeroblob(9000)) AS BLOB)", i);
        run(db, sql);
    }
    run(db, "COMMIT");
}

static void write_journal(void) { ELSEWHERE({ sqlite3 *db; assert(!sqlite3_open(file(""), &db)); run(db, "PRAGMA page_size=1024;" TABLE); many(db, 200); }); }

static void write_wal(void) { ELSEWHERE({ sqlite3 *db; assert(!sqlite3_open(file(""), &db)); run(db, "PRAGMA journal_mode=WAL;PRAGMA wal_autocheckpoint=0;" TABLE); many(db, 200); }); }

// The list of tables spreads over pages on which passwords stood before, and what stood there is still between its rows.
static void write_reused(void) {
    ELSEWHERE({
        sqlite3 *db;
        assert(!sqlite3_open(file(""), &db));
        run(db, "PRAGMA page_size=1024;PRAGMA secure_delete=OFF;" TABLE);
        many(db, 200);
        run(db, "DELETE FROM logins WHERE date_created>=10");
        char sql[128];
        for (int i = 0; i < 60; i++) {
            snprintf(sql, sizeof sql, "CREATE TABLE other%d(a,b,c,d,e,f,g,h)", i);
            run(db, sql);
        }
    });
}

// The first page a long password goes on is there, and names a next one that is not. What comes after it in the row is lost too.
static void write_broken(void) {
    ELSEWHERE({
        sqlite3 *db;
        char word[WORD + 1];
        char sql[512];
        make_word(word);
        assert(!sqlite3_open(file(""), &db));
        run(db, "PRAGMA page_size=4096;" TABLE "INSERT INTO logins VALUES('https://a.test/','u',X'763130',0,3)");
        snprintf(sql, sizeof sql, "INSERT INTO logins VALUES('https://b.test/','u',CAST('%s'||hex(zeroblob(9000))||'%s' AS BLOB),0,2)", word, word);
        run(db, sql);
        run(db, "INSERT INTO logins VALUES('https://c.test/','u',X'763130',0,1)");
        assert(!sqlite3_close(db));
        FILE *f = fopen(file(""), "r+b");
        static uint8_t page[4096];
        for (int n = 1; f && fread(page, 1, sizeof page, f) == sizeof page; n++) {
            // A page in the middle of a chain names the one behind it and holds nothing but what hex(zeroblob()) is made of.
            if (page[0] || page[1] || page[2] || page[3] != n + 1 || page[4] != '0' || page[4095] != '0') continue;
            assert(!fseek(f, -(long)sizeof page, SEEK_CUR) && fwrite("\x7f\xff\xff\xff", 1, 4, f) == 4 && !fclose(f));
            _exit(0);
        }
        _exit(1);
    });
}

// Reads all there is, and says how many rows had a password that could be had.
static int read_all(unsigned q, int *rows) {
    Reader *r;
    int found = 0, code = bloodia_rows_open(root, profile, q, &r);
    *rows = 0;
    if (code) return code;
    while ((code = bloodia_rows_next(r)) > 0) {
        if (code == 2) continue;
        ++*rows;
        int n = q == READ ? bloodia_rows_blob(r, 2, NULL, 0) : 0;
        if (n <= 0) continue;
        uint8_t *own = malloc((size_t)n);
        assert(own);
        if (bloodia_rows_blob(r, 2, own, (size_t)n) == n) found++;
        wipe(own, (size_t)n);
        free(own);
    }
    bloodia_rows_close(r);
    return found;
}

// SQLite can only be told such things before its first use. So when it still listens, it has read none of this and has no copy.
static int untouched(void) { return sqlite3_config(SQLITE_CONFIG_SERIALIZED) == SQLITE_OK; }

static int look(const char *name, int counted, int readable, int opened) {
    int rows, had = in_memory() == 0;
    read_all(COUNT, &rows);
    size_t left = in_memory();
    fprintf(stderr, "%s: counted %d, %zu left in memory; ", name, rows, left);
    int good = had && !left && rows == counted, found = read_all(READ, &rows);
    left = in_memory();
    good = good && !left && rows == readable && found == opened && untouched();
    fprintf(stderr, "read %d with %d passwords, %zu left in memory, SQLite %s\n", rows, found, left, untouched() ? "had none of it" : "was used");
    return good;
}

// Each in a process of its own, so that one leaves nothing to the next.
static int look_at(const char *name, void (*write)(void), int counted, int readable, int opened) {
    write();
    pid_t child = fork();
    assert(child >= 0);
    if (!child) _exit(!look(name, counted, readable, opened));
    int status;
    assert(waitpid(child, &status, 0) == child);
    remove_files();
    return status != 0;
}

int main(void) {
    char dir[] = "/tmp/left.XXXXXX";
    assert(mkdtemp(dir) && !chdir(dir) && realpath(".", root) && !mkdir("profile", 0700) && realpath("profile", profile));
    int bad = look_at("small pages", write_journal, 200, 199, 199);
    bad += look_at("a log beside it", write_wal, 200, 199, 199);
    bad += look_at("pages used again", write_reused, 10, 9, 9);
    bad += look_at("a broken chain", write_broken, 3, 2, 2);
    // One that is being written is left alone, and nothing of it stays either.
    write_journal();
    int rows, fd = open(file("-journal"), O_CREAT | O_WRONLY, 0600);
    assert(write(fd, "\xd9\xd5\x05\xf9\x20\xa1\x63\xd7", 8) == 8 && !close(fd));
    bad += read_all(READ, &rows) != LOCKED || in_memory();
    remove_files();
    assert(!rmdir("profile") && !chdir("/") && !rmdir(dir));
    return bad;
}
