// Reads one table of a database file without SQLite, for the files that hold passwords. SQLite makes copies of what it reads and
// gives that memory back as it is, and its one allocator is shared with the engine and the system. This reads from the buffer of
// image.c alone, keeps nothing, and all of it is wiped with that buffer. The answers are those of `bloodia_rows_*`.
#pragma once
#include "profile.h"

typedef struct Table Table;
enum { CHROMIUM_LOGINS, CHROMIUM_ACCOUNT_LOGINS, COUNT_CHROMIUM_LOGINS, COUNT_CHROMIUM_ACCOUNT_LOGINS,
    FIREFOX_LOGINS, FIREFOX_SYNCED_LOGINS, COUNT_FIREFOX_LOGINS, COUNT_FIREFOX_SYNCED_LOGINS, TABLE_PLANS };

int table_open(const char *profile, unsigned plan, Table **out);
uint64_t table_total(const Table *t);
int table_next(Table *t);
int table_int(Table *t, unsigned column, int64_t *value);
// With `size` 0 it says how long the value is. `text` may not have a zero in it.
int table_bytes(Table *t, unsigned column, int text, uint8_t *out, size_t size);
void table_close(Table *t);
