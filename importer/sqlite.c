#include "table.h"
#include <limits.h>
#include <sqlite3.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

// Count before restricting the sort. Check the stored length before requesting
// the value so one large field cannot hit SQLite's per-value allocation limit.
#define WEB " AND typeof(url)='text' AND typeof(visit_count)='integer'" \
    " AND (title IS NULL OR (typeof(title)='text' AND octet_length(title)<=65536))" \
    " AND CASE WHEN octet_length(url)<=65536 THEN url GLOB 'https://*' OR url GLOB 'http://*' END"
#define CHROME " FROM main.urls NOT INDEXED WHERE hidden=0 AND last_visit_time>0"
#define FIREFOX " FROM main.moz_places NOT INDEXED WHERE hidden=0 AND visit_count>0 AND last_visit_date>0"
// With session restore on, Safari saves private windows too. Exclude every
// private group, even when another window also claims it as a local group.
#define SAFARI_TABS " FROM main.windows AS w NOT INDEXED JOIN main.bookmarks AS b NOT INDEXED" \
    " ON b.parent=w.active_tab_group_id WHERE w.is_last_session=1 AND w.date_closed IS NULL" \
    " AND b.type=0 AND b.deleted=0 AND b.date_closed IS NULL" \
    " AND b.parent NOT IN (SELECT private_tab_group_id FROM main.windows NOT INDEXED WHERE private_tab_group_id IS NOT NULL)"

// `blobs` has a bit for each column of bytes. All others are numbers or text.
static const struct { const char *file, *table, *count, *sql; unsigned blobs; } queries[] = {
    {"History", "urls", "SELECT count(*)" CHROME,
        "SELECT url,title,visit_count,last_visit_time" CHROME WEB
        " AND typeof(last_visit_time)='integer' ORDER BY last_visit_time DESC LIMIT 10000"},
    {"places.sqlite", "moz_places", "SELECT count(*)" FIREFOX,
        "SELECT url,title,visit_count,last_visit_date" FIREFOX WEB
        " AND typeof(last_visit_date)='integer' ORDER BY last_visit_date DESC LIMIT 10000"},
    {"places.sqlite", "moz_bookmarks",
        "SELECT count(*) FROM main.moz_bookmarks NOT INDEXED WHERE (type IS NULL OR type!=3) AND (guid IS NULL OR "
        "guid NOT IN ('root________','toolbar_____','menu________','unfiled_____','mobile______','tags________'))",
        "SELECT b.id,b.type,b.parent,b.position,b.title,p.url,b.dateAdded,b.guid "
        "FROM main.moz_bookmarks AS b NOT INDEXED LEFT JOIN main.moz_places AS p NOT INDEXED ON b.fk=p.id "
        "WHERE b.type IN (1,2) AND (b.title IS NULL OR octet_length(b.title)<=65536) "
        "AND (p.url IS NULL OR octet_length(p.url)<=65536) AND (b.guid IS NULL OR octet_length(b.guid)<=65536) LIMIT 250000"},
    // Rank ids, not text. The last visit can have no title. In that case
    // take the newest title for the page but keep its latest visit time.
    {"History.db", "history_items",
        "SELECT count(*) FROM main.history_items NOT INDEXED WHERE visit_count>0",
        "SELECT url,title,visit_count,CAST((last+978307200.0)*1000000 AS INTEGER) FROM "
        "(SELECT id,history_item,max(visit_time) OVER (PARTITION BY history_item) AS last,"
        "row_number() OVER (PARTITION BY history_item ORDER BY typeof(title)='null',visit_time DESC,id DESC) AS pick "
        "FROM main.history_visits NOT INDEXED WHERE typeof(id)='integer' AND typeof(history_item)='integer' "
        "AND typeof(visit_time) IN ('integer','real')) AS v "
        "CROSS JOIN main.history_items AS i NOT INDEXED ON i.id=v.history_item "
        "CROSS JOIN main.history_visits AS h NOT INDEXED ON h.id=v.id "
        "WHERE pick=1 AND visit_count>0 AND last>=0 AND last+978307200.0<9000000000000" WEB
        " ORDER BY last DESC LIMIT 10000"},
    {"SafariTabs.db", "windows", "SELECT count(*)" SAFARI_TABS,
        "SELECT w.id,b.url,b.title" SAFARI_TABS
        " AND typeof(w.id)='integer' AND w.id>0 AND typeof(b.parent)='integer' AND b.parent>0"
        " AND typeof(w.local_tab_group_id)='integer' AND w.local_tab_group_id=b.parent"
        " AND typeof(w.private_tab_group_id)='integer' AND w.private_tab_group_id>0"
        " AND typeof(b.order_index)='integer' AND typeof(b.id)='integer'"
        " AND typeof(b.url)='text' AND octet_length(b.url)<=65536"
        " AND (b.title IS NULL OR (typeof(b.title)='text' AND octet_length(b.title)<=65536))"
        " ORDER BY w.id,b.order_index,b.id LIMIT 50000"},
    // Firefox: what tells the right main password, and the keys, all locked with it.
    {"key4.db", "metaData", "SELECT count(*) FROM main.metaData NOT INDEXED WHERE id='password'",
        "SELECT item1,item2 FROM main.metaData NOT INDEXED WHERE id='password' AND typeof(item1)='blob' AND typeof(item2)='blob'"
        " AND octet_length(item1)<=1024 AND octet_length(item2)<=4096 LIMIT 1", 1 << 0 | 1 << 1},
    {"key4.db", "nssPrivate", "SELECT count(*) FROM main.nssPrivate NOT INDEXED",
        "SELECT a11,a102,a3 FROM main.nssPrivate NOT INDEXED WHERE typeof(a11)='blob' AND octet_length(a11)<=4096"
        " AND (a102 IS NULL OR (typeof(a102)='blob' AND octet_length(a102)<=1024))"
        " AND (a3 IS NULL OR (typeof(a3)='blob' AND octet_length(a3)<=1024)) LIMIT 1000", 1 << 0 | 1 << 1 | 1 << 2}
};

enum { STATEMENTS = sizeof queries / sizeof *queries };

typedef struct {
    // For a file with passwords, which SQLite never sees (see table.h). Then the rest is empty.
    Table *table;
    Snapshot copy;
    sqlite3 *db;
    sqlite3_stmt *stmt;
    int rows, bytes, steps, ready;
    unsigned blobs;
    time_t start;
    uint64_t total;
} Reader;

static int expired(void *ctx) {
    Reader *r = ctx;
    struct timespec now;
    return --r->steps < 0 || clock_gettime(CLOCK_MONOTONIC, &now) || now.tv_sec - r->start >= 10;
}

static int authorize(void *unused, int op, const char *a, const char *b, const char *db, const char *origin) {
    (void)unused; (void)a; (void)db;
    if (!origin && op == SQLITE_FUNCTION && b &&
        (!strcmp(b, "count") || !strcmp(b, "typeof") || !strcmp(b, "octet_length") || !strcmp(b, "glob") ||
         !strcmp(b, "max") || !strcmp(b, "row_number")))
        return SQLITE_OK;
    return !origin && (op == SQLITE_SELECT || op == SQLITE_READ) ? SQLITE_OK : SQLITE_DENY;
}

// Only after preparing with NO_VTAB and views off. Also reject generated columns,
// which can evaluate expressions even on a simple read.
static int plain(sqlite3 *db, const char *table) {
    sqlite3_stmt *info = NULL;
    char sql[80];
    snprintf(sql, sizeof sql, "PRAGMA main.table_xinfo(%s)", table);
    if (sqlite3_prepare_v3(db, sql, -1, SQLITE_PREPARE_NO_VTAB, &info, NULL) || !info) return 0;
    int rc, columns = 0;
    while ((rc = sqlite3_step(info)) == SQLITE_ROW) {
        if (sqlite3_column_count(info) != 7 || sqlite3_column_int(info, 6)) break;
        columns++;
    }
    sqlite3_finalize(info);
    return columns && rc == SQLITE_DONE;
}

static int prepare_reader(Reader *r, const char *path, unsigned q) {
    int flags = SQLITE_OPEN_READONLY | SQLITE_OPEN_PRIVATECACHE | SQLITE_OPEN_NOFOLLOW;
    if (sqlite3_open_v2(path, &r->db, flags, NULL)) return DAMAGED;
    sqlite3 *db = r->db;
    struct timespec now;
    if (clock_gettime(CLOCK_MONOTONIC, &now)) return DAMAGED;
    r->start = now.tv_sec;
    r->steps = 350000;
    r->rows = 250000;
    r->bytes = 64 << 20;
    r->blobs = queries[q].blobs;
    sqlite3_progress_handler(db, 1000, expired, r);
    sqlite3_limit(db, SQLITE_LIMIT_LENGTH, 1 << 20);
    sqlite3_limit(db, SQLITE_LIMIT_SQL_LENGTH, 65536);
    sqlite3_limit(db, SQLITE_LIMIT_COLUMN, 256);
    sqlite3_limit(db, SQLITE_LIMIT_EXPR_DEPTH, 64);
    sqlite3_limit(db, SQLITE_LIMIT_ATTACHED, 0);
    // Extension loading stays disabled. Only the built-ins above may run.
    if (sqlite3_db_config(db, SQLITE_DBCONFIG_DEFENSIVE, 1, NULL) ||
        sqlite3_db_config(db, SQLITE_DBCONFIG_TRUSTED_SCHEMA, 0, NULL) ||
        sqlite3_db_config(db, SQLITE_DBCONFIG_ENABLE_TRIGGER, 0, NULL) ||
        sqlite3_db_config(db, SQLITE_DBCONFIG_ENABLE_VIEW, 0, NULL) ||
        sqlite3_exec(db, "PRAGMA query_only=ON;PRAGMA automatic_index=OFF;PRAGMA mmap_size=0", NULL, NULL, NULL) ||
        sqlite3_prepare_v3(db, queries[q].sql, -1, SQLITE_PREPARE_NO_VTAB, &r->stmt, NULL) ||
        !plain(db, queries[q].table) || (q == 2 && !plain(db, "moz_places")) || (q == 3 && !plain(db, "history_visits")) ||
        (q == 4 && !plain(db, "bookmarks")) || sqlite3_set_authorizer(db, authorize, NULL)) return DAMAGED;
    // Only after checking all tables, including the join, run the count.
    sqlite3_finalize(r->stmt);
    r->stmt = NULL;
    if (sqlite3_prepare_v3(db, queries[q].count, -1, SQLITE_PREPARE_NO_VTAB, &r->stmt, NULL) ||
        sqlite3_step(r->stmt) != SQLITE_ROW) return DAMAGED;
    r->total = sqlite3_column_int64(r->stmt, 0);
    sqlite3_finalize(r->stmt);
    r->stmt = NULL;
    return sqlite3_prepare_v3(db, queries[q].sql, -1, SQLITE_PREPARE_NO_VTAB, &r->stmt, NULL) ||
           !sqlite3_stmt_readonly(r->stmt) ? DAMAGED : 0;
}

void bloodia_rows_close(Reader *r) {
    if (r->table) {
        table_close(r->table);
        free(r);
        return;
    }
    sqlite3_finalize(r->stmt);
    sqlite3_close(r->db);
    discard(&r->copy);
    free(r);
}

int bloodia_rows_open(const char *root, const char *profile, unsigned q, Reader **out) {
    if (q >= STATEMENTS + TABLE_PLANS) return DAMAGED;
    Reader *r = calloc(1, sizeof *r);
    if (!r) return NO_COPY;
    if (q >= STATEMENTS) {
        int status = table_open(profile, q - STATEMENTS, &r->table);
        if (status) free(r);
        else *out = r;
        return status;
    }
    int status = snapshot(&r->copy, root, profile, queries[q].file);
    if (!status) {
        char path[PATH_MAX];
        int n = snprintf(path, sizeof path, "%s/" COPY_DIR "/" COPY_FILE, root);
        status = n < 0 || n >= (int)sizeof path ? NO_COPY : prepare_reader(r, path, q);
        int rc = r->db ? sqlite3_errcode(r->db) : SQLITE_OK;
        if (status && (rc == SQLITE_CORRUPT || rc == SQLITE_NOTADB)) status = CHANGED;
    }
    if (status) { bloodia_rows_close(r); return status; }
    *out = r;
    return 0;
}

uint64_t bloodia_rows_total(Reader *r) { return r->table ? table_total(r->table) : r->total; }

int bloodia_rows_next(Reader *r) {
    if (r->table) return table_next(r->table);
    r->ready = 0;
    if (r->rows < 0 || expired(r)) return DAMAGED;
    int rc = sqlite3_step(r->stmt);
    if (rc == SQLITE_DONE) { r->rows = -1; return 0; }
    if (rc == SQLITE_CORRUPT || rc == SQLITE_NOTADB) return CHANGED;
    if (rc != SQLITE_ROW || --r->rows < 0) return DAMAGED;
    int left = r->bytes;
    for (int i = 0; i < sqlite3_column_count(r->stmt); ++i) {
        int type = sqlite3_column_type(r->stmt, i);
        if (type == SQLITE_INTEGER || type == SQLITE_NULL) continue;
        if (type != (r->blobs >> i & 1 ? SQLITE_BLOB : SQLITE_TEXT)) return 2;
        if (type == SQLITE_TEXT ? !sqlite3_column_text(r->stmt, i) : sqlite3_column_bytes(r->stmt, i) && !sqlite3_column_blob(r->stmt, i)) return DAMAGED;
        int n = sqlite3_column_bytes(r->stmt, i);
        if (n > 65536 || (left -= n) < 0) return 2;
    }
    r->bytes = left;
    r->ready = 1;
    return 1;
}

static int field(Reader *r, unsigned i, int type) {
    if (!r->ready || i >= (unsigned)sqlite3_column_count(r->stmt)) return DAMAGED;
    int actual = sqlite3_column_type(r->stmt, i);
    return actual == SQLITE_NULL ? 0 : actual == type ? 1 : DAMAGED;
}

int bloodia_rows_int(Reader *r, unsigned i, int64_t *value) {
    if (r->table) return table_int(r->table, i, value);
    int present = field(r, i, SQLITE_INTEGER);
    if (present > 0) *value = sqlite3_column_int64(r->stmt, i);
    return present;
}

int bloodia_rows_text(Reader *r, unsigned i, uint8_t *buf, size_t size) {
    if (r->table) return table_bytes(r->table, i, 1, buf, size);
    int present = field(r, i, SQLITE_TEXT);
    if (present <= 0) return present;
    const unsigned char *text = sqlite3_column_text(r->stmt, i);
    int n = sqlite3_column_bytes(r->stmt, i);
    if (!text || memchr(text, 0, n)) return DAMAGED;
    if (size) {
        if (size != (size_t)n) return DAMAGED;
        memcpy(buf, text, size);
    }
    return n;
}

// Bytes as they are.
int bloodia_rows_blob(Reader *r, unsigned i, uint8_t *buf, size_t size) {
    if (r->table) return table_bytes(r->table, i, 0, buf, size);
    int present = field(r, i, SQLITE_BLOB);
    if (present <= 0) return present;
    const void *bytes = sqlite3_column_blob(r->stmt, i);
    int n = sqlite3_column_bytes(r->stmt, i);
    if ((n && !bytes) || (size && size != (size_t)n)) return DAMAGED;
    if (size) memcpy(buf, bytes, size);
    return n;
}
