// The format is at https://www.sqlite.org/fileformat2.html. Everything in the file is untrusted.
#include "table.h"
#include <stdlib.h>
#include <string.h>
#include <strings.h>

enum { FIELDS = 5, DEPTH = 20, MOST_ROWS = 250000, MOST_STEPS = 4000000, MOST_PAYLOAD = 16 << 20, MOST_NAME = 4096, MOST_BLOB = 65536 };

// Where a row begins on its page, and where it goes on.
typedef struct { const uint8_t *start; size_t local, size; uint32_t next; } Cell;
typedef enum { NOTHING, WHOLE, REAL, BYTES, TEXT } Kind;
typedef struct { Kind kind; size_t at, size; int64_t whole; } Field;
typedef struct { const uint8_t *page, *head; size_t cells, i; int leaf; } Level;
// `bytes` is how much all rows together may still have.
typedef struct { Level levels[DEPTH]; int depth; size_t visits, bytes; } Walk;

// The columns in the order of the answers. One without a name is not read. In Chromium's the last decides whether a row counts.
// Of Firefox's all rows count: one that is gone or was changed still says so.
typedef struct { const char *file, *table, *columns[FIELDS]; int firefox; } Plan;
#define LOGINS(file, password, date) {file, "logins", {"signon_realm", "username_value", password, date, "blacklisted_by_user"}, 0}
#define FIREFOX(fields) {"logins.db", "loginsL", {"guid", "origin", "httpRealm", "is_deleted", fields}, 1}, \
    {"logins.db", "loginsM", {"guid", "origin", "httpRealm", "is_overridden", fields}, 1}
static const Plan plans[TABLE_PLANS] = {
    LOGINS("Login Data", "password_value", "date_created"), LOGINS("Login Data For Account", "password_value", "date_created"),
    LOGINS("Login Data", NULL, NULL), LOGINS("Login Data For Account", NULL, NULL),
    FIREFOX("secFields"), FIREFOX(NULL),
};

struct Table {
    Image image;
    const Plan *plan;
    size_t pages, steps, rows;
    uint32_t root;
    int columns[FIELDS];
    Walk walk;
    Cell cell;
    Field fields[FIELDS];
    uint64_t total;
    int ready;
};

static uint32_t word(const uint8_t *p) { return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }
static size_t half(const uint8_t *p) { return (size_t)p[0] << 8 | p[1]; }

static const uint8_t *page_at(const Table *t, uint32_t number) {
    return number && number <= t->pages ? t->image.bytes + (size_t)(number - 1) * t->image.page : NULL;
}

// A number of one to nine bytes. Returns how many, or 0 when it goes past the end.
static size_t varint(const uint8_t *p, const uint8_t *end, uint64_t *out) {
    uint64_t n = 0;
    for (size_t i = 0; i < 9 && p + i < end; i++) {
        if (i == 8) return *out = n << 8 | p[i], 9;
        n = n << 7 | (p[i] & 0x7f);
        if (!(p[i] & 0x80)) return *out = n, i + 1;
    }
    return 0;
}

// Copies a part of the row to where the caller wants it, from its page and from those it goes on to.
static int fetch(Table *t, const Cell *c, size_t from, size_t size, uint8_t *out) {
    if (from > c->size || size > c->size - from) return DAMAGED;
    if (from < c->local) {
        size_t n = c->local - from < size ? c->local - from : size;
        memcpy(out, c->start + from, n);
        out += n;
        from += n;
        size -= n;
    }
    size_t at = c->local, room = t->image.usable - 4;
    for (uint32_t number = c->next; size; at += room) {
        const uint8_t *p = page_at(t, number);
        if (!p || !t->steps) return DAMAGED;
        t->steps--;
        number = word(p);
        if (from >= at + room) continue;
        size_t skip = from - at, n = room - skip < size ? room - skip : size;
        memcpy(out, p + 4 + skip, n);
        out += n;
        from += n;
        size -= n;
    }
    return 0;
}

static int enter(Table *t, Walk *w, uint32_t number) {
    const uint8_t *p = page_at(t, number);
    // No page is in a table twice.
    if (!p || w->depth == DEPTH || ++w->visits > t->pages) return CHANGED;
    const uint8_t *head = p + (number == 1 ? 100 : 0);
    int leaf = head[0] == 13;
    size_t cells = half(head + 3);
    if ((!leaf && head[0] != 5) || (size_t)(head - p) + (leaf ? 8 : 12) + 2 * cells > t->image.usable) return CHANGED;
    w->levels[w->depth++] = (Level){p, head, cells, 0, leaf};
    return 0;
}

static int read_cell(const Table *t, const Level *l, size_t at, Cell *c) {
    const uint8_t *p = l->page + at, *end = l->page + t->image.usable;
    uint64_t size, row;
    size_t n = varint(p, end, &size), m = n ? varint(p + n, end, &row) : 0;
    if (!m || size > t->image.size) return CHANGED;
    p += n + m;
    size_t usable = t->image.usable, most = usable - 35, least = (usable - 12) * 32 / 255 - 23, local = size;
    if (size > most) {
        local = least + (size - least) % (usable - 4);
        if (local > most) local = least;
    }
    if ((size_t)(end - p) < local + (local < size ? 4 : 0)) return CHANGED;
    *c = (Cell){p, local, size, local < size ? word(p + local) : 0};
    return 0;
}

// The next row of the table: 1, 0 after the last, or an error.
static int step(Table *t, Walk *w, Cell *c) {
    while (w->depth) {
        Level *l = &w->levels[w->depth - 1];
        if (l->i > l->cells || (l->leaf && l->i == l->cells)) {
            w->depth--;
            continue;
        }
        size_t i = l->i++, at = i < l->cells ? half(l->head + (l->leaf ? 8 : 12) + 2 * i) : 0;
        if (i < l->cells && at + 4 > t->image.usable) return CHANGED;
        int status = l->leaf ? read_cell(t, l, at, c) : enter(t, w, word(i < l->cells ? l->page + at : l->head + 8));
        if (status) return status;
        if (!l->leaf) continue;
        // Each row has its own place in the file. More than the file has can only be the same row, named again and again.
        if (c->size > w->bytes) return DAMAGED;
        w->bytes -= c->size;
        return 1;
    }
    return 0;
}

// Finds these columns in the row, by their numbers. -1 is none.
static int read_fields(Table *t, const Cell *c, const int *columns, Field *fields, int count) {
    uint8_t head[2048];
    uint64_t size = 0;
    size_t first = c->size < 9 ? c->size : 9, n = 0;
    int status = c->size > MOST_PAYLOAD ? DAMAGED : fetch(t, c, 0, first, head);
    if (!status) n = varint(head, head + first, &size);
    if (!status && (!n || size < n || size > sizeof head || size > c->size)) status = DAMAGED;
    if (!status) status = fetch(t, c, 0, size, head);
    memset(fields, 0, sizeof *fields * (size_t)count);
    size_t at = size;
    for (int column = 0; !status && n < size; column++) {
        static const uint8_t sizes[] = {0, 1, 2, 3, 4, 6, 8, 8, 0, 0};
        uint64_t type;
        size_t m = varint(head + n, head + size, &type);
        n += m;
        uint64_t long_as = type >= 12 ? (type - 12) / 2 : type < 10 ? sizes[type] : 0;
        if (!m || type == 10 || type == 11 || long_as > c->size - at) { status = DAMAGED; break; }
        for (int i = 0; !status && i < count; i++) {
            if (columns[i] != column) continue;
            Field *f = &fields[i];
            *f = (Field){type >= 12 ? type & 1 ? TEXT : BYTES : type == 7 ? REAL : type ? WHOLE : NOTHING, at, long_as, type == 9};
            if (f->kind != WHOLE || type > 7) continue;
            uint8_t b[8];
            if ((status = fetch(t, c, at, long_as, b))) break;
            uint64_t v = b[0] & 0x80 ? ~UINT64_C(0) : 0;
            for (size_t j = 0; j < long_as; j++) v = v << 8 | b[j];
            f->whole = (int64_t)v;
            wipe(b, sizeof b);
        }
        at += long_as;
    }
    // A damaged row can have anything stand where its types should.
    wipe(head, sizeof head);
    return status;
}

static int begins(Table *t, const Field *f, const char *text, int whole) {
    uint8_t b[32];
    size_t n = strlen(text);
    if (f->kind != TEXT || f->size < n || n > sizeof b || (whole && f->size != n)) return 0;
    int same = !fetch(t, &t->cell, f->at, n, b) && !strncasecmp((const char *)b, text, n);
    wipe(b, sizeof b);
    return same;
}

// The next word of a statement, without quotes, or one sign. Returns 0 at the end.
static int next_word(const char **p, char *out, size_t room) {
    const char *s = *p;
    for (;;) {
        while (*s == ' ' || (*s >= '\t' && *s <= '\r')) s++;
        if (s[0] == '-' && s[1] == '-') while (*s && *s != '\n') s++;
        else if (s[0] == '/' && s[1] == '*') {
            for (s += 2; *s && (s[0] != '*' || s[1] != '/'); s++) {}
            if (*s) s += 2;
        } else break;
    }
    if (!*s) return 0;
    size_t n = 0;
    char quote = *s == '[' ? ']' : *s == '"' || *s == '`' || *s == '\'' ? *s : 0;
    int kind = quote ? 2 : 1;
    if (quote) {
        for (s++; *s && (*s != quote || s[1] == quote); s++) {
            if (*s == quote) s++;
            if (n + 1 < room) out[n++] = *s;
        }
        if (*s) s++;
    } else do if (n + 1 < room) out[n++] = *s; while (!strchr("(),", *s++) && *s && !strchr("(), \t\n\v\f\r\"'`[", *s));
    out[n] = 0;
    *p = s;
    return kind;
}

// Finds the numbers of the plan's columns in the statement that made the table.
static int find_columns(Table *t, const char *sql) {
    static const char *const no_column[] = {"CONSTRAINT", "PRIMARY", "UNIQUE", "CHECK", "FOREIGN"};
    char name[64];
    int kind, depth = 0, column = -1, fresh = 0, missing = 0;
    for (int i = 0; i < FIELDS; i++) t->columns[i] = -1;
    while ((kind = next_word(&sql, name, sizeof name))) {
        int sign = kind == 1 && (name[0] == '(' || name[0] == ')' || name[0] == ',') && !name[1];
        if (sign) {
            if (name[0] == '(') fresh = ++depth == 1;
            else if (name[0] == ')' && --depth == 0) break;
            else if (name[0] == ',' && depth == 1) fresh = 1;
            continue;
        }
        // One that is worked out is not in the rows, and moves the others.
        if (kind == 1 && depth == 1 && !fresh && !strcasecmp(name, "AS")) return DAMAGED;
        if (!fresh) continue;
        fresh = 0;
        for (size_t i = 0; kind == 1 && i < sizeof no_column / sizeof *no_column; i++) if (!strcasecmp(name, no_column[i])) depth += 1000;
        if (depth >= 1000) break;
        column++;
        for (int i = 0; i < FIELDS; i++) if (t->plan->columns[i] && !strcasecmp(name, t->plan->columns[i])) t->columns[i] = column;
    }
    for (int i = 0; i < FIELDS; i++) missing |= t->plan->columns[i] && t->columns[i] < 0;
    return missing ? DAMAGED : 0;
}

// Looks the table up in the list of them, which is a table too and begins on the first page.
static int find_table(Table *t) {
    static const int columns[] = {0, 1, 3, 4};
    Walk w = {.bytes = t->image.size};
    int status = enter(t, &w, 1);
    while (!status && (status = step(t, &w, &t->cell)) == 1) {
        Field f[4];
        status = 0;
        if (read_fields(t, &t->cell, columns, f, 4) || !begins(t, &f[0], "table", 1) || !begins(t, &f[1], t->plan->table, 1)) continue;
        if (f[2].kind != WHOLE || f[2].whole < 2 || (uint64_t)f[2].whole > t->pages || f[3].kind != TEXT || f[3].size > 65536) return DAMAGED;
        t->root = (uint32_t)f[2].whole;
        char *sql = calloc(1, f[3].size + 1);
        if (!sql) return NO_COPY;
        status = fetch(t, &t->cell, f[3].at, f[3].size, (uint8_t *)sql);
        if (!status) status = find_columns(t, sql);
        wipe(sql, f[3].size);
        free(sql);
        return status;
    }
    return status ? status : DAMAGED;
}

static int rewind_rows(Table *t) {
    t->walk = (Walk){.bytes = t->image.size};
    t->rows = 0;
    return enter(t, &t->walk, t->root);
}

// The next login that counts: none for a site never to save for, and none of another site's account, which has no password.
// 1, 0 after the last, 2 for a damaged one, or an error.
static int next_login(Table *t) {
    int status;
    while ((status = step(t, &t->walk, &t->cell)) == 1) {
        if (++t->rows > MOST_ROWS) return DAMAGED;
        if (read_fields(t, &t->cell, t->columns, t->fields, FIELDS)) return 2;
        if (t->plan->firefox) return 1;
        const Field *never = &t->fields[FIELDS - 1];
        if (never->kind == WHOLE && !never->whole && !begins(t, &t->fields[0], "federation://", 0)) return 1;
    }
    return status;
}

int table_open(const char *profile, unsigned plan, Table **out) {
    Table *t = plan < TABLE_PLANS ? calloc(1, sizeof *t) : NULL;
    if (!t) return NO_COPY;
    t->plan = &plans[plan];
    t->steps = MOST_STEPS;
    int status = image_load(&t->image, profile, t->plan->file);
    if (!status) {
        t->pages = t->image.size / t->image.page;
        // Only UTF-8.
        status = word(t->image.bytes + 56) != 1 ? DAMAGED : find_table(t);
    }
    if (!status) status = rewind_rows(t);
    while (!status) {
        int row = next_login(t);
        if (row < 0) status = row;
        if (row <= 0) break;
        t->total++;
    }
    if (!status) status = rewind_rows(t);
    if (status) table_close(t);
    else *out = t;
    return status;
}

uint64_t table_total(const Table *t) { return t->total; }

int table_next(Table *t) {
    t->ready = 0;
    int row = next_login(t);
    if (row != 1) return row;
    if (t->plan->firefox) {
        const Field *f = t->fields;
        t->ready = f[0].kind == TEXT && f[0].size <= MOST_NAME && f[1].kind == TEXT && f[1].size <= MOST_NAME &&
            (f[4].kind == TEXT || f[4].kind == NOTHING) && f[4].size <= MOST_BLOB;
        return t->ready ? 1 : 2;
    }
    const Field *site = &t->fields[0], *user = &t->fields[1], *password = &t->fields[2];
    if (site->kind != TEXT || site->size > MOST_NAME || (user->kind != TEXT && user->kind != NOTHING) || user->size > MOST_NAME ||
        (password->kind != BYTES && password->kind != NOTHING) || password->size > MOST_BLOB) return 2;
    return t->ready = 1;
}

int table_int(Table *t, unsigned column, int64_t *value) {
    if (!t->ready || column >= FIELDS || t->columns[column] < 0) return DAMAGED;
    *value = t->fields[column].kind == WHOLE ? t->fields[column].whole : 0;
    // Firefox: only whether there is one, which says that the browser asked for the password and not a page.
    if (t->plan->firefox && column == 2) *value = t->fields[column].kind != NOTHING;
    return 1;
}

int table_bytes(Table *t, unsigned column, int text, uint8_t *out, size_t size) {
    if (!t->ready || column >= FIELDS || t->columns[column] < 0) return DAMAGED;
    const Field *f = &t->fields[column];
    if (f->kind == NOTHING) return 0;
    if ((f->kind != TEXT && (text || f->kind != BYTES)) || (size && size != f->size)) return DAMAGED;
    if (size && (fetch(t, &t->cell, f->at, size, out) || (text && memchr(out, 0, size)))) {
        wipe(out, size);
        return DAMAGED;
    }
    return (int)f->size;
}

void table_close(Table *t) {
    image_drop(&t->image);
    wipe(t, sizeof *t);
    free(t);
}
