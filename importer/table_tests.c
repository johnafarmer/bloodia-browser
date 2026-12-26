// The small reader of table.c has to say of every login what SQLite says of it.
#include "table.h"
#include <assert.h>
#include <limits.h>
#include <sqlite3.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static void run(sqlite3 *db, const char *sql) {
    if (!sqlite3_exec(db, sql, NULL, NULL, NULL)) return;
    fprintf(stderr, "%s\n", sqlite3_errmsg(db));
    abort();
}

static void same_bytes(Table *t, unsigned column, sqlite3_stmt *row) {
    int n = sqlite3_column_bytes(row, (int)column), text = column < 2;
    assert(table_bytes(t, column, text, NULL, 0) == n);
    if (!n) return;
    const void *want = text ? (const void *)sqlite3_column_text(row, (int)column) : sqlite3_column_blob(row, (int)column);
    uint8_t *got = malloc((size_t)n);
    assert(got && table_bytes(t, column, text, got, (size_t)n) == n && !memcmp(got, want, (size_t)n));
    free(got);
}

// Names in quotes, a comment with a comma and a bracket in it, numbers of every length, and columns added later.
static const char *const tables[] = {
    "CREATE TABLE logins(id INTEGER PRIMARY KEY,signon_realm,username_value,password_value,date_created,blacklisted_by_user)",
    "CREATE TABLE 'logins' (\"blacklisted_by_user\" INTEGER DEFAULT (1+(2)), -- a, (comment\n x DECIMAL(3,4), [password_value] BLOB,"
    " `date_created` INTEGER /* , */, SIGNON_REALM TEXT DEFAULT 'a,)(b''', y, CONSTRAINT z UNIQUE (x))",
};

static void compare(const char *profile, const char *path, int page, int wal, const char *table) {
    sqlite3 *db;
    char sql[1024];
    assert(!sqlite3_open(path, &db));
    snprintf(sql, sizeof sql, "PRAGMA page_size=%d;%sBEGIN", page, wal ? "PRAGMA journal_mode=WAL;PRAGMA wal_autocheckpoint=0;" : "");
    run(db, sql);
    for (int i = 0; i < 30; i++) {
        snprintf(sql, sizeof sql, "CREATE TABLE other%d(a, b)", i);
        run(db, sql);
    }
    run(db, table);
    if (table != tables[0]) run(db, "ALTER TABLE logins ADD COLUMN username_value TEXT");
    run(db, "WITH RECURSIVE n(i) AS (VALUES(1) UNION ALL SELECT i+1 FROM n WHERE i<400) INSERT INTO logins(signon_realm,username_value,"
        "password_value,date_created,blacklisted_by_user) SELECT CASE i%7 WHEN 0 THEN 'federation://a.test/'||i ELSE 'https://'||i||'.test/' END,"
        "CASE i%5 WHEN 0 THEN NULL ELSE 'u'||hex(zeroblob(i%90*i%900)) END,"
        "CASE i%9 WHEN 0 THEN NULL WHEN 1 THEN x'' ELSE CAST(hex(randomblob(i*(i%30)%9000)) AS BLOB) END,(1<<(i%62))*(1-i%2*2)-i,i%11=3 FROM n");
    run(db, "DELETE FROM logins WHERE date_created%3=1;COMMIT");
    sqlite3_stmt *row;
    assert(!sqlite3_prepare_v2(db, "SELECT signon_realm,username_value,password_value,date_created FROM logins WHERE blacklisted_by_user=0"
        " AND signon_realm NOT LIKE 'federation://%' ORDER BY rowid", -1, &row, NULL));
    Table *t;
    int64_t made;
    uint64_t rows = 0;
    assert(!table_open(profile, CHROMIUM_LOGINS, &t));
    while (sqlite3_step(row) == SQLITE_ROW) {
        assert(table_next(t) == 1);
        for (unsigned i = 0; i < 3; i++) same_bytes(t, i, row);
        assert(table_int(t, 3, &made) == 1 && made == sqlite3_column_int64(row, 3));
        rows++;
    }
    assert(rows > 150 && !table_next(t) && table_total(t) == rows);
    table_close(t);
    // The one that counts knows no password and no time.
    assert(!table_open(profile, COUNT_CHROMIUM_LOGINS, &t) && table_total(t) == rows && table_next(t) == 1);
    assert(table_bytes(t, 2, 0, NULL, 0) == DAMAGED && table_int(t, 3, &made) == DAMAGED && table_bytes(t, 0, 1, NULL, 0) > 0);
    table_close(t);
    assert(!sqlite3_finalize(row) && !sqlite3_close(db));
}

int main(void) {
    char dir[] = "/tmp/table.XXXXXX", profile[PATH_MAX], path[PATH_MAX + 16], side[PATH_MAX + 32];
    assert(mkdtemp(dir) && realpath(dir, profile));
    snprintf(path, sizeof path, "%s/Login Data", profile);
    static const int pages[] = {512, 1024, 4096, 65536};
    static const char *const ends[] = {"", "-wal", "-shm", "-journal"};
    for (int i = 0; i < 16; i++) {
        compare(profile, path, pages[i % 4], i / 4 % 2, tables[i / 8]);
        for (int j = 0; j < 4; j++) {
            snprintf(side, sizeof side, "%s%s", path, ends[j]);
            unlink(side);
        }
    }
    static const char *const bad[] = {
        "CREATE VIEW logins AS SELECT 1 signon_realm", "CREATE TABLE logins(signon_realm,username_value)",
        "CREATE TABLE logins(signon_realm,username_value AS (upper(signon_realm)),password_value,date_created,blacklisted_by_user)",
        "CREATE TABLE logins(signon_realm PRIMARY KEY,username_value,password_value,date_created,blacklisted_by_user) WITHOUT ROWID",
        "PRAGMA encoding='UTF-16';CREATE TABLE logins(signon_realm,username_value,password_value,date_created,blacklisted_by_user)",
    };
    for (size_t i = 0; i < sizeof bad / sizeof *bad; i++) {
        sqlite3 *db;
        Table *t;
        assert(!sqlite3_open(path, &db));
        run(db, bad[i]);
        assert(!sqlite3_close(db) && table_open(profile, CHROMIUM_LOGINS, &t) < 0 && !unlink(path));
    }
    assert(!rmdir(profile));
}
