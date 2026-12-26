// Calls over D-Bus on a thread of its own, which ends when `out`, a pipe, has no reader any more: closing that end is how the
// window's thread calls it off, at any moment and without waiting.
#pragma once
#include "bus.h"
#include <poll.h>
#include <string.h>
#include <time.h>

#define BUS "org.freedesktop.DBus"

// How long the bus and a program on it may take to answer, which D-Bus gives any call. The program may have to start first.
#define ANSWER_MS 25000
// How often the thread looks whether it is still wanted.
#define BEAT_MS 200

static int64_t now_ms(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec * 1000 + t.tv_nsec / 1000000;
}

static bool called_off(int out) {
    struct pollfd end = {.fd = out};
    return poll(&end, 1, 0) > 0;
}

// The next message, or NULL when the bus is gone, the time is up or nobody waits any more.
static void *next(void *conn, int out, int64_t until) {
    bool open = true;
    while (true) {
        void *m = bus.connection_pop_message(conn);
        if (m || !open || now_ms() >= until || called_off(out)) return m;
        open = bus.connection_read_write(conn, BEAT_MS);
    }
}

static bool same(const char *a, const char *b) { return a && b && !strcmp(a, b); }

// Sends the call and returns its answer, or NULL if it failed. Any program on the bus can answer a call it overhears, so only
// `from` is believed, a name the bus itself gave out, and the bus when it says that the call failed.
static void *call(void *conn, int out, void *m, const char *from) {
    uint32_t serial = 0;
    bool sent = bus.connection_send(conn, m, &serial);
    bus.message_unref(m);
    int64_t until = now_ms() + ANSWER_MS;
    while (sent && (m = next(conn, out, until))) {
        int type = bus.message_get_type(m);
        const char *sender = bus.message_get_sender(m);
        bool answer = ((type == 2 && same(sender, from)) || (type == 3 && (same(sender, from) || same(sender, BUS))))
            && bus.message_get_reply_serial(m) == serial;
        if (answer && type == 2) return m;
        bus.message_unref(m);
        if (answer) break;
    }
    return NULL;
}

static void *ask_bus(const char *what) { return bus.message_new_method_call(BUS, "/org/freedesktop/DBus", BUS, what); }

// Joins the bus, and has it say when the program with this `name` ends.
static bool join(void *conn, int out, const char *name) {
    void *m = ask_bus("Hello");
    if (!m || !(m = call(conn, out, m, BUS))) return false;
    bus.message_unref(m);
    char match[256];
    snprintf(match, sizeof match, "type='signal',sender='" BUS "',member='NameOwnerChanged',arg0='%s'", name);
    bus.bus_add_match(conn, match, NULL);
    return true;
}

// Finds the name that only that program's own connection has, and starts the program if it does not run yet.
static bool find_owner(void *conn, int out, const char *name, char *found, size_t size) {
    const char *owner;
    uint32_t none = 0;
    Iter at;
    void *m = ask_bus("StartServiceByName");
    if (!m) return false;
    bus.message_iter_init_append(m, &at);
    bus.message_iter_append_basic(&at, 's', &name);
    bus.message_iter_append_basic(&at, 'u', &none);
    // One that was started by hand cannot be started by the bus, and may be there all the same.
    if ((m = call(conn, out, m, BUS))) bus.message_unref(m);
    if (!(m = ask_bus("GetNameOwner"))) return false;
    bus.message_iter_init_append(m, &at);
    bus.message_iter_append_basic(&at, 's', &name);
    if (!(m = call(conn, out, m, BUS))) return false;
    bool fits = bus.message_iter_init(m, &at) && text(&at, &owner) && strlen(owner) < size;
    if (fits) strcpy(found, owner);
    bus.message_unref(m);
    return fits;
}

// Whether the message says that `owner` left the bus, and what it showed with it.
static bool ended(void *m, const char *owner) {
    Iter at;
    const char *name, *before;
    return bus.message_is_signal(m, BUS, "NameOwnerChanged") && same(bus.message_get_sender(m), BUS)
        && bus.message_iter_init(m, &at) && text(&at, &name) && text(&at, &before) && same(before, owner);
}
