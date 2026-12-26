#pragma once
#include <stddef.h>
#include <stdint.h>

enum { MISSING = -1, REFUSED = -2, DAMAGED = -3, NO_COPY = -4, LOCKED = -5, CHANGED = -6 };
int profile_dir(const char *path);
int profile_error(void);
int bloodia_clear_import(const char *root);
int bloodia_source(const char *profile, const char *name, uint64_t limit, uint64_t *size);
int bloodia_read(int fd, uint8_t *bytes, size_t size);
void bloodia_done(int fd);

// One scratch folder per caller. Hold the lock on the caller's own directory until close.
#define COPY_DIR ".bloodia-import"
#define COPY_FILE "data"
typedef struct { int root, dir; } Snapshot;
int snapshot(Snapshot *s, const char *root, const char *profile, const char *name);
void discard(Snapshot *s);

// See image.c. `image_load` leaves nothing to drop when it fails. Its pages are whole ones of `page` bytes, from 512 to 65536,
// of which the first `usable` hold something, at least 480.
typedef struct { uint8_t *bytes; size_t size, page, usable; } Image;
int image_load(Image *m, const char *profile, const char *name);
void image_drop(Image *m);
void wipe(void *bytes, size_t size);
