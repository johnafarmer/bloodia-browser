#include "sqlite.c"
#include <assert.h>
#include <errno.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

static sqlite3 *make(const char *sql) {
    sqlite3 *db;
    assert(!sqlite3_open("profile/History", &db));
    assert(!sqlite3_exec(db, sql, NULL, NULL, NULL));
    return db;
}

static const char *files[] = {"profile/History", "profile/History-wal", "profile/History-shm", "profile/History-journal"};

static void drop(sqlite3 *db) {
    assert(!sqlite3_close(db));
    // System SQLite can retain sidecars after closing the fixture writer.
    for (size_t i = 0; i < sizeof files / sizeof *files; ++i)
        assert(!unlink(files[i]) || errno == ENOENT);
    assert(access(COPY_DIR, F_OK));
}

#define SCHEMA "CREATE TABLE urls(url,title,visit_count,last_visit_time,hidden);"
#define ADD "INSERT INTO urls VALUES ('https://a.test/',NULL,7,42,0);"

int main(void) {
    char dir[] = "/tmp/rows.XXXXXX", root[PATH_MAX], profile[PATH_MAX];
    assert(mkdtemp(dir) && !chdir(dir) && realpath(".", root));
    assert(!mkdir("profile", 0700) && realpath("profile", profile));
    Reader *r;
    sqlite3 *db = make("PRAGMA journal_mode=WAL;" SCHEMA ADD "BEGIN EXCLUSIVE;" ADD);
    struct stat before[4] = {0};
    for (int i = 0; i < 4; ++i) assert(!stat(files[i], &before[i]) || errno == ENOENT);
    assert(!bloodia_rows_open(root, profile, 0, &r));
    assert(sqlite3_db_readonly(r->db, "main") == 1 && bloodia_rows_next(r) == 1);
    int64_t value;
    uint8_t bytes[15];
    assert(bloodia_rows_int(r, 2, &value) == 1 && value == 7);
    assert(bloodia_rows_text(r, 0, bytes, 15) == 15 && !memcmp(bytes, "https://a.test/", 15));
    assert(bloodia_rows_text(r, 1, bytes, 15) == 0);
    assert(!bloodia_rows_next(r));
    bloodia_rows_close(r);
    for (int i = 0; i < 4; ++i) {
        struct stat after = {0};
        assert(!stat(files[i], &after) || errno == ENOENT);
        assert(after.st_ino == before[i].st_ino && after.st_size == before[i].st_size && after.st_mtime == before[i].st_mtime);
    }
    assert(!sqlite3_exec(db, "ROLLBACK", NULL, NULL, NULL));
    drop(db);

    db = make(SCHEMA ADD ADD);
    for (int i = 0; i < 3; i++) {
        assert(!bloodia_rows_open(root, profile, 0, &r));
        assert(bloodia_rows_next(r) == 1);
        if (!i) r->bytes = 1;
        if (i == 1) r->rows = 0;
        if (i == 2) r->start -= 11;
        assert(bloodia_rows_next(r) == (i == 0 ? 2 : DAMAGED));
        bloodia_rows_close(r);
    }
    drop(db);
    db = make(SCHEMA
        "WITH RECURSIVE n(i) AS (VALUES(1) UNION ALL SELECT i+1 FROM n WHERE i<250001) "
        "INSERT INTO urls SELECT 'https://a.test/', NULL,1,250002-i,0 FROM n;"
        "INSERT INTO urls VALUES ('file:///a',NULL,1,300000,0),"
        "('https://b.test/',cast(zeroblob(2097152) AS text),1,300001,0),"
        "('https://c.test/',7,1,300002,0);");
    assert(!bloodia_rows_open(root, profile, 0, &r));
    assert(bloodia_rows_total(r) == 250004);
    for (int i = 0; i < 10000; i++) {
        assert(bloodia_rows_next(r) == 1);
        assert(bloodia_rows_int(r, 3, &value) == 1 && value == 250001-i);
    }
    assert(!bloodia_rows_next(r));
    bloodia_rows_close(r);
    drop(db);
    const char *bad[] = {
        "CREATE VIEW urls AS SELECT 'a' url, 'b' title, 1 visit_count, 2 last_visit_time, 0 hidden",
        "CREATE VIRTUAL TABLE urls USING fts5(url,title,visit_count,last_visit_time,hidden)",
        "CREATE TABLE urls(url,title AS (upper(url)),visit_count,last_visit_time,hidden)",
    };
    for (size_t i = 0; i < sizeof bad / sizeof *bad; i++) {
        db = make(bad[i]);
        assert(bloodia_rows_open(root, profile, 0, &r) == DAMAGED);
        drop(db);
    }
    assert(!sqlite3_open("profile/History.db", &db));
    assert(!sqlite3_exec(db,
        "CREATE TABLE history_items(id INTEGER PRIMARY KEY,url,visit_count);"
        "CREATE TABLE history_visits(id INTEGER PRIMARY KEY,history_item,visit_time,title);"
        "INSERT INTO history_items VALUES (1,'https://a.test/',7),(2,'https://b.test/',1),(3,'file:///a',1);"
        "INSERT INTO history_visits VALUES (1,1,2.25,NULL),(2,1,0,'A'),(3,2,1,'B'),(4,3,5,'C');"
        "INSERT INTO history_items VALUES (4,'https://d.test/',1);"
        "INSERT INTO history_visits VALUES (5,4,9,cast(zeroblob(2097152) AS text));",
        NULL, NULL, NULL));
    assert(!bloodia_rows_open(root, profile, 3, &r) && bloodia_rows_total(r) == 4);
    assert(bloodia_rows_next(r) == 1 && bloodia_rows_int(r, 3, &value) == 1 && value == 978307202250000);
    assert(bloodia_rows_text(r, 1, bytes, 1) == 1 && bytes[0] == 'A');
    assert(bloodia_rows_int(r, 2, &value) == 1 && value == 7);
    assert(bloodia_rows_next(r) == 1 && bloodia_rows_int(r, 3, &value) == 1 && value == 978307201000000);
    assert(!bloodia_rows_next(r));
    bloodia_rows_close(r);
    assert(!sqlite3_exec(db, "DROP TABLE history_visits; CREATE VIEW history_visits AS "
        "SELECT 1 id,1 history_item,1 visit_time,'bad' title;", NULL, NULL, NULL));
    assert(bloodia_rows_open(root, profile, 3, &r) == DAMAGED);
    assert(!sqlite3_close(db) && !unlink("profile/History.db"));
    assert(!sqlite3_open("profile/SafariTabs.db", &db));
    assert(!sqlite3_exec(db,
        "CREATE TABLE windows(id,active_tab_group_id,local_tab_group_id,private_tab_group_id,is_last_session,date_closed);"
        "CREATE TABLE bookmarks(id,parent,type,deleted,date_closed,order_index,url,title);"
        "INSERT INTO windows VALUES (1,6,6,7,1,NULL),(2,10,9,10,1,NULL),(3,12,12,13,0,NULL),"
        "(4,15,15,16,1,1),(5,18,17,19,1,NULL),(6,10,10,20,1,NULL),(7,21,21,NULL,1,NULL);"
        "INSERT INTO bookmarks VALUES (1,6,0,0,NULL,1,'b','B'),(2,6,0,0,NULL,0,'a','A'),"
        "(3,10,0,0,NULL,0,'private',''),(4,12,0,0,NULL,0,'old',''),(5,15,0,0,NULL,0,'closed',''),"
        "(6,6,0,1,NULL,0,'deleted',''),(7,6,0,0,1,0,'closed',''),(8,18,0,0,NULL,0,'unknown',''),"
        "(9,21,0,0,NULL,0,'unknown','');", NULL, NULL, NULL));
    assert(!bloodia_rows_open(root, profile, 4, &r) && bloodia_rows_total(r) == 4);
    assert(bloodia_rows_next(r) == 1 && bloodia_rows_text(r, 1, bytes, 1) == 1 && bytes[0] == 'a');
    assert(bloodia_rows_next(r) == 1 && bloodia_rows_text(r, 1, bytes, 1) == 1 && bytes[0] == 'b');
    assert(!bloodia_rows_next(r));
    bloodia_rows_close(r);
    assert(!sqlite3_close(db) && !unlink("profile/SafariTabs.db"));
    assert(!rmdir("profile") && !chdir("/") && !rmdir(dir));
}
