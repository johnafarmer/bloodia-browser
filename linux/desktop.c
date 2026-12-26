// What Bloodia asks of the machine beside the engine and the window: where its own files are, and whether the person's
// desktop is light, wants little motion and saves power. The desktop's portal answers that over D-Bus and tells of every
// change.
// All of it runs on a thread of its own: a bus that takes the connection and stays silent would hold up the window for good.
#define _GNU_SOURCE
#include "bus.h"
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <string.h>

// The folder this library is in, or "".
const char *bloodia_folder(void) {
    static char path[PATH_MAX];
    Dl_info info;
    if (!dladdr((void *)bloodia_folder, &info) || !info.dli_fname || !realpath(info.dli_fname, path)) return "";
    char *slash = strrchr(path, '/');
    if (slash) *slash = 0;
    return path;
}

// The end of a pipe the window's thread reads, or -1. Each byte in it is what `bloodia_look_read` returns.
static int heard = -1;

// Only the bus's thread uses these.
static void *conn;
static uint32_t asked, asked_power;
static bool light, calm_portal, calm_gnome, saver;

#define PORTAL "org.freedesktop.portal.Settings"
#define LOOKS  "org.freedesktop.appearance"
#define GNOME  "org.gnome.desktop.interface"
#define POWER  "org.freedesktop.portal.PowerProfileMonitor"
#define PROPS  "org.freedesktop.DBus.Properties"
#define SAVER  "power-saver-enabled"

// A portal without this answers with an error, and then nothing is saved.
static void ask_power(void) {
    bus.bus_add_match(conn, "type='signal',interface='" PROPS "',member='PropertiesChanged',path='" DESKTOP_PATH "',arg0='" POWER "'", NULL);
    void *m = bus.message_new_method_call(DESKTOP, DESKTOP_PATH, PROPS, "Get");
    if (!m) return;
    Iter args;
    const char *of = POWER, *name = SAVER;
    bus.message_iter_init_append(m, &args);
    bus.message_iter_append_basic(&args, 's', &of);
    bus.message_iter_append_basic(&args, 's', &name);
    bus.connection_send(conn, m, &asked_power);
    bus.message_unref(m);
}

// Asks for the settings and for word of changes.
static bool ask(void) {
    if (!load() || !(conn = bus.bus_get_private(0, NULL))) return false;
    bus.connection_set_exit_on_disconnect(conn, 0);
    bus.bus_add_match(conn, "type='signal',interface='" PORTAL "',member='SettingChanged'", NULL);
    void *m = bus.message_new_method_call(DESKTOP, DESKTOP_PATH, PORTAL, "ReadAll");
    if (!m) return true;
    Iter args, names;
    const char *looks = LOOKS, *gnome = GNOME;
    bus.message_iter_init_append(m, &args);
    bus.message_iter_open_container(&args, 'a', "s", &names);
    bus.message_iter_append_basic(&names, 's', &looks);
    bus.message_iter_append_basic(&names, 's', &gnome);
    bus.message_iter_close_container(&args, &names);
    bus.connection_send(conn, m, &asked);
    bus.message_unref(m);
    ask_power();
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
    if (!strcmp(space, POWER) && !strcmp(key, SAVER) && type == 'b') saver = n;
}

// a{sv}
static void learn_keys(const char *space, Iter *at) {
    if (bus.message_iter_get_arg_type(at) != 'a') return;
    Iter keys;
    bus.message_iter_recurse(at, &keys);
    for (; bus.message_iter_get_arg_type(&keys) == 'e'; bus.message_iter_next(&keys)) {
        Iter entry;
        const char *key;
        bus.message_iter_recurse(&keys, &entry);
        if (text(&entry, &key)) learn(space, key, &entry);
    }
}

// a{sa{sv}}
static void learn_all(Iter *at) {
    if (bus.message_iter_get_arg_type(at) != 'a') return;
    Iter spaces;
    bus.message_iter_recurse(at, &spaces);
    for (; bus.message_iter_get_arg_type(&spaces) == 'e'; bus.message_iter_next(&spaces)) {
        Iter space;
        const char *name;
        bus.message_iter_recurse(&spaces, &space);
        if (text(&space, &name)) learn_keys(name, &space);
    }
}

// Takes in what has come. Returns whether any of it was about the look.
static bool hear(void) {
    bool news = false;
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
        bool power = bus.message_get_type(m) == 2 && bus.message_get_reply_serial(m) == asked_power;
        if ((power || bus.message_is_signal(m, PROPS, "PropertiesChanged")) && bus.message_iter_init(m, &at)) {
            news = true;
            if (power) learn(POWER, SAVER, &at);
            else if (text(&at, &space) && !strcmp(space, POWER)) learn_keys(space, &at);
        }
        bus.message_unref(m);
    }
    return news;
}

// Runs until the bus is gone or nobody reads the pipe any more.
static void *follow(void *end) {
    int out = (int)(intptr_t)end;
    bool open = ask();
    while (open) {
        open = bus.connection_read_write(conn, -1);
        if (!hear()) continue;
        uint8_t look = 1 | (light ? 2 : 0) | (calm_portal || calm_gnome ? 4 : 0) | (saver ? 8 : 0);
        if (write(out, &look, 1) != 1) break;
    }
    if (conn) {
        bus.connection_close(conn);
        bus.connection_unref(conn);
    }
    close(out);
    return NULL;
}

// Starts to follow the desktop's look. Returns the descriptor to watch, or -1 without a session bus.
int32_t bloodia_look_open(void) {
    char path[64];
    int ends[2];
    if (!bus_address(path, sizeof path)) return -1;
    if (heard >= 0 || pipe2(ends, O_CLOEXEC) != 0) return -1;
    fcntl(ends[0], F_SETFL, O_NONBLOCK);
    // A silent bus never lets go of its thread, so nobody waits for its end.
    if (!begin(follow, (void *)(intptr_t)ends[1])) {
        close(ends[0]);
        close(ends[1]);
        return -1;
    }
    return heard = ends[0];
}

// Reads what has come. Returns 0 for no news, or 1, plus 2 for a light desktop, plus 4 for little motion, plus 8 while power
// is saved. -1 when the bus is gone and its descriptor must not be watched any more.
int32_t bloodia_look_read(void) {
    uint8_t looks[64];
    ssize_t n = read(heard, looks, sizeof looks);
    return n > 0 ? looks[n - 1] : n < 0 && (errno == EAGAIN || errno == EINTR) ? 0 : -1;
}

void bloodia_look_close(void) {
    if (heard >= 0) close(heard);
    heard = -1;
}
