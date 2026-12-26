// The key another browser has with the system. The system asks the person, so this waits as long as they do, on the thread for
// long work. It ends early when `out`, the end of a pipe one writes to, has no reader any more.
#pragma once
#include <stddef.h>
#include <stdint.h>

// KEY_REFUSED: the person said no. KEY_LOCKED: it is there, and the system does not give it.
enum { KEY_REFUSED = -1, KEY_LOCKED = -2, KEY_MISSING = -3, KEY_CALLED_OFF = -4 };

// Returns the length of the key. `service` and `account` name it on a Mac, `application` on Linux.
int bloodia_browser_key(int out, const char *service, const char *account, const char *application, uint8_t *key, size_t room);

// Whether the system keeps a key for the engine. Without one the engine only disguises what it saves.
int bloodia_keeps_keys(int out);
