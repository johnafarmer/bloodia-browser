// The parts of libdbus that Bloodia uses. It is loaded while running, because the engine and every desktop bring it and
// building needs no headers then. Each file that includes this has its own table of the same functions.
#pragma once
#include <dlfcn.h>
#include <pthread.h>
#include <signal.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

typedef struct { _Alignas(16) char bytes[128]; } Iter; // DBusMessageIter is 72 bytes

#define CALLS(X) \
    X(void *, bus_get_private, (int, void *)) \
    X(void, bus_add_match, (void *, const char *, void *)) \
    X(void *, connection_open_private, (const char *, void *)) \
    X(void, connection_set_exit_on_disconnect, (void *, uint32_t)) \
    X(uint32_t, connection_send, (void *, void *, uint32_t *)) \
    X(uint32_t, connection_read_write, (void *, int)) \
    X(void *, connection_pop_message, (void *)) \
    X(void, connection_close, (void *)) \
    X(void, connection_unref, (void *)) \
    X(uint32_t, threads_init_default, (void)) \
    X(void *, message_new_method_call, (const char *, const char *, const char *, const char *)) \
    X(void, message_unref, (void *)) \
    X(int, message_get_type, (void *)) \
    X(uint32_t, message_get_reply_serial, (void *)) \
    X(const char *, message_get_sender, (void *)) \
    X(const char *, message_get_path, (void *)) \
    X(uint32_t, message_is_signal, (void *, const char *, const char *)) \
    X(uint32_t, message_iter_init, (void *, Iter *)) \
    X(void, message_iter_init_append, (void *, Iter *)) \
    X(uint32_t, message_iter_open_container, (Iter *, int, const char *, Iter *)) \
    X(uint32_t, message_iter_close_container, (Iter *, Iter *)) \
    X(uint32_t, message_iter_append_basic, (Iter *, int, const void *)) \
    X(int, message_iter_get_arg_type, (Iter *)) \
    X(void, message_iter_recurse, (Iter *, Iter *)) \
    X(uint32_t, message_iter_next, (Iter *)) \
    X(void, message_iter_get_basic, (Iter *, void *)) \
    X(void, message_iter_get_fixed_array, (Iter *, void *, int *))

#define FIELD(result, name, args) result (*name) args;
static struct { CALLS(FIELD) } bus;

static bool load(void) {
    void *lib = dlopen("libdbus-1.so.3", RTLD_NOW | RTLD_LOCAL);
    if (!lib) return false;
#define FIND(result, name, args) \
    if (!(*(void **)&bus.name = dlsym(lib, "dbus_" #name))) return false;
    CALLS(FIND)
    return bus.threads_init_default();
}

#define DESKTOP "org.freedesktop.portal.Desktop"
#define DESKTOP_PATH "/org/freedesktop/portal/desktop"

// The session bus's address, or NULL without one. libdbus would start a bus of its own then.
static const char *bus_address(char *space, size_t size) {
    const char *given = getenv("DBUS_SESSION_BUS_ADDRESS");
    if (given && *given) return given;
    snprintf(space, size, "/run/user/%u/bus", (unsigned)getuid());
    if (access(space, F_OK) != 0) return NULL;
    snprintf(space, size, "unix:path=/run/user/%u/bus", (unsigned)getuid());
    return space;
}

// Reads a text and steps past it.
static bool text(Iter *at, const char **out) {
    if (bus.message_iter_get_arg_type(at) != 's') return false;
    bus.message_iter_get_basic(at, out);
    bus.message_iter_next(at);
    return true;
}

// Runs `work` on a thread nobody waits for. Signals stay with the engine's threads, and a pipe without a reader is an error.
static bool begin(void *(*work)(void *), void *given) {
    pthread_t thread;
    sigset_t all, before;
    sigfillset(&all);
    pthread_sigmask(SIG_SETMASK, &all, &before);
    bool started = pthread_create(&thread, NULL, work, given) == 0;
    pthread_sigmask(SIG_SETMASK, &before, NULL);
    if (started) pthread_detach(thread);
    return started;
}
