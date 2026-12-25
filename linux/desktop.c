// What Bloodia asks of the machine beside the engine and the window: where its own files are, and whether the person's
// desktop is light and wants little motion. The desktop's portal answers that over D-Bus and tells of every change.
// libdbus is loaded while running, because the engine and every desktop bring it and building needs no headers then.
#define _GNU_SOURCE
#include <dlfcn.h>
#include <limits.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

// The folder this library is in, or "".
const char *bloodia_folder(void) {
    static char path[PATH_MAX];
    Dl_info info;
    if (!dladdr((void *)bloodia_folder, &info) || !info.dli_fname || !realpath(info.dli_fname, path)) return "";
    char *slash = strrchr(path, '/');
    if (slash) *slash = 0;
    return path;
}

typedef struct { _Alignas(16) char bytes[128]; } Iter; // DBusMessageIter is 72 bytes

#define CALLS(X) \
    X(void *, bus_get_private, (int, void *)) \
    X(void, bus_add_match, (void *, const char *, void *)) \
    X(void, connection_set_exit_on_disconnect, (void *, uint32_t)) \
    X(uint32_t, connection_get_unix_fd, (void *, int *)) \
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
    X(uint32_t, message_is_signal, (void *, const char *, const char *)) \
    X(uint32_t, message_iter_init, (void *, Iter *)) \
    X(void, message_iter_init_append, (void *, Iter *)) \
    X(uint32_t, message_iter_open_container, (Iter *, int, const char *, Iter *)) \
    X(uint32_t, message_iter_close_container, (Iter *, Iter *)) \
    X(uint32_t, message_iter_append_basic, (Iter *, int, const void *)) \
    X(int, message_iter_get_arg_type, (Iter *)) \
    X(void, message_iter_recurse, (Iter *, Iter *)) \
    X(uint32_t, message_iter_next, (Iter *)) \
    X(void, message_iter_get_basic, (Iter *, void *))

#define FIELD(result, name, args) result (*name) args;
static struct { CALLS(FIELD) } bus;

static void *conn;
static uint32_t asked;
static bool light, calm_portal, calm_gnome;

#define PORTAL "org.freedesktop.portal.Settings"
#define LOOKS  "org.freedesktop.appearance"
#define GNOME  "org.gnome.desktop.interface"

static bool load(void) {
    void *lib = dlopen("libdbus-1.so.3", RTLD_NOW | RTLD_LOCAL);
    if (!lib) return false;
#define FIND(result, name, args) \
    if (!(*(void **)&bus.name = dlsym(lib, "dbus_" #name))) return false;
    CALLS(FIND)
    return true;
}

// Asks for the settings and for word of changes. Returns the descriptor to watch, or -1 without a session bus.
int32_t bloodia_look_open(void) {
    char path[64];
    snprintf(path, sizeof path, "/run/user/%u/bus", (unsigned)getuid());
    // Without either of these libdbus would start a bus of its own.
    if (!getenv("DBUS_SESSION_BUS_ADDRESS") && access(path, F_OK) != 0) return -1;
    if (conn || !load() || !bus.threads_init_default() || !(conn = bus.bus_get_private(0, NULL))) return -1;
    bus.connection_set_exit_on_disconnect(conn, 0);
    bus.bus_add_match(conn, "type='signal',interface='" PORTAL "',member='SettingChanged'", NULL);
    void *m = bus.message_new_method_call("org.freedesktop.portal.Desktop", "/org/freedesktop/portal/desktop", PORTAL, "ReadAll");
    if (m) {
        Iter args, names;
        const char *looks = LOOKS, *gnome = GNOME;
        bus.message_iter_init_append(m, &args);
        bus.message_iter_open_container(&args, 'a', "s", &names);
        bus.message_iter_append_basic(&names, 's', &looks);
        bus.message_iter_append_basic(&names, 's', &gnome);
        bus.message_iter_close_container(&args, &names);
        bus.connection_send(conn, m, &asked);
        bus.message_unref(m);
    }
    bus.connection_read_write(conn, 0);
    int fd = -1;
    return bus.connection_get_unix_fd(conn, &fd) ? fd : -1;
}

static bool text(Iter *at, const char **out) {
    if (bus.message_iter_get_arg_type(at) != 's') return false;
    bus.message_iter_get_basic(at, out);
    bus.message_iter_next(at);
    return true;
}

static void learn(const char *space, const char *key, Iter *value) {
    Iter in = *value;
    while (bus.message_iter_get_arg_type(&in) == 'v') {
        Iter next;
        bus.message_iter_recurse(&in, &next);
        in = next;
    }
    int type = bus.message_iter_get_arg_type(&in);
    uint32_t n = 0;
    if (type != 'u' && type != 'b') return;
    bus.message_iter_get_basic(&in, &n);
    // 1 asks for dark, 2 for light. A desktop without a wish is a light one.
    if (!strcmp(space, LOOKS) && !strcmp(key, "color-scheme") && type == 'u') light = n != 1;
    if (!strcmp(space, LOOKS) && !strcmp(key, "reduced-motion") && type == 'u') calm_portal = n == 1;
    if (!strcmp(space, GNOME) && !strcmp(key, "enable-animations") && type == 'b') calm_gnome = !n;
}

// a{sa{sv}}
static void learn_all(Iter *at) {
    if (bus.message_iter_get_arg_type(at) != 'a') return;
    Iter spaces;
    bus.message_iter_recurse(at, &spaces);
    for (; bus.message_iter_get_arg_type(&spaces) == 'e'; bus.message_iter_next(&spaces)) {
        Iter space, keys;
        const char *name;
        bus.message_iter_recurse(&spaces, &space);
        if (!text(&space, &name) || bus.message_iter_get_arg_type(&space) != 'a') continue;
        bus.message_iter_recurse(&space, &keys);
        for (; bus.message_iter_get_arg_type(&keys) == 'e'; bus.message_iter_next(&keys)) {
            Iter entry;
            const char *key;
            bus.message_iter_recurse(&keys, &entry);
            if (text(&entry, &key)) learn(name, key, &entry);
        }
    }
}

// Reads what has come. Returns 0 for no news, or 1, plus 2 for a light desktop, plus 4 for little motion. -1 when the bus
// is gone and its descriptor must not be watched any more.
int32_t bloodia_look_read(void) {
    if (!conn) return -1;
    bool news = false, open = bus.connection_read_write(conn, 0);
    void *m;
    while ((m = bus.connection_pop_message(conn))) {
        Iter at;
        const char *space, *key;
        bool answer = bus.message_get_type(m) == 2 && bus.message_get_reply_serial(m) == asked;
        if ((answer || bus.message_is_signal(m, PORTAL, "SettingChanged")) && bus.message_iter_init(m, &at)) {
            news = true;
            if (answer) learn_all(&at);
            else if (text(&at, &space) && text(&at, &key)) learn(space, key, &at);
        }
        bus.message_unref(m);
    }
    if (news) return 1 | (light ? 2 : 0) | (calm_portal || calm_gnome ? 4 : 0);
    return open ? 0 : -1;
}

void bloodia_look_close(void) {
    if (!conn) return;
    bus.connection_close(conn);
    bus.connection_unref(conn);
    conn = NULL;
}
