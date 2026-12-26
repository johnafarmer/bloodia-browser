// Linux: the desktop's keyring, by the D-Bus interface org.freedesktop.secrets. While it is unlocked it asks nobody.
#define _GNU_SOURCE
#include "../linux/calls.h"
#include "keys.h"
#include <fcntl.h>

#define SECRETS "org.freedesktop.secrets"
#define SECRETS_PATH "/org/freedesktop/secrets"
#define SERVICE "org.freedesktop.Secret.Service"
#define PROMPT "org.freedesktop.Secret.Prompt"
#define ITEM "org.freedesktop.Secret.Item"

typedef struct { void *conn; int out; char owner[256]; } Ring;

static pthread_once_t once = PTHREAD_ONCE_INIT;
static bool loaded;
static void load_once(void) { loaded = load(); }

static void leave(Ring *r) {
    if (!r->conn) return;
    bus.connection_close(r->conn);
    bus.connection_unref(r->conn);
}

static bool enter(Ring *r, int out, const char *name) {
    char space[64];
    const char *where = bus_address(space, sizeof space);
    pthread_once(&once, load_once);
    *r = (Ring){.out = out};
    // Not `bus_get_private`: that waits for a silent bus for good.
    if (!where || !loaded || !(r->conn = bus.connection_open_private(where, NULL))) return false;
    bus.connection_set_exit_on_disconnect(r->conn, 0);
    return join(r->conn, out, name) && find_owner(r->conn, out, name, r->owner, sizeof r->owner);
}

static void *method(Ring *r, const char *path, const char *interface, const char *name) {
    return bus.message_new_method_call(r->owner, path, interface, name);
}

// Copies the path the reader stands at. "/" stands for none.
static bool path_at(Iter *at, char *path, size_t size) {
    const char *found;
    if (bus.message_iter_get_arg_type(at) != 'o') return false;
    bus.message_iter_get_basic(at, &found);
    if (strlen(found) >= size) return false;
    strcpy(path, found);
    return strcmp(path, "/") != 0;
}

// The first path in a list, and past the list.
static bool first_path(Iter *at, char *path, size_t size) {
    if (bus.message_iter_get_arg_type(at) != 'a') return false;
    Iter list;
    bus.message_iter_recurse(at, &list);
    bus.message_iter_next(at);
    return path_at(&list, path, size);
}

// Has the key come as it is. Whoever could listen on the person's own bus can ask the keyring as well.
static bool open_session(Ring *r, char *session, size_t size) {
    const char *how = "plain", *nothing = "";
    Iter at, value;
    void *m = method(r, SECRETS_PATH, SERVICE, "OpenSession");
    if (!m) return false;
    bus.message_iter_init_append(m, &at);
    bus.message_iter_append_basic(&at, 's', &how);
    bus.message_iter_open_container(&at, 'v', "s", &value);
    bus.message_iter_append_basic(&value, 's', &nothing);
    bus.message_iter_close_container(&at, &value);
    if (!(m = call(r->conn, r->out, m, r->owner))) return false;
    bool good = bus.message_iter_init(m, &at) && bus.message_iter_next(&at) && path_at(&at, session, size);
    bus.message_unref(m);
    return good;
}

static void add_attribute(Iter *list, const char *name, const char *value) {
    Iter entry;
    bus.message_iter_open_container(list, 'e', NULL, &entry);
    bus.message_iter_append_basic(&entry, 's', &name);
    bus.message_iter_append_basic(&entry, 's', &value);
    bus.message_iter_close_container(list, &entry);
}

// Finds the item of `application`: 1 open, 0 locked, or KEY_MISSING.
static int search(Ring *r, const char *application, const char *schema, char *item, size_t size) {
    Iter at, list;
    void *m = method(r, SECRETS_PATH, SERVICE, "SearchItems");
    if (!m) return KEY_MISSING;
    bus.message_iter_init_append(m, &at);
    bus.message_iter_open_container(&at, 'a', "{ss}", &list);
    add_attribute(&list, "application", application);
    if (schema) add_attribute(&list, "xdg:schema", schema);
    bus.message_iter_close_container(&at, &list);
    if (!(m = call(r->conn, r->out, m, r->owner))) return KEY_MISSING;
    int found = KEY_MISSING;
    if (bus.message_iter_init(m, &at)) found = first_path(&at, item, size) ? 1 : first_path(&at, item, size) ? 0 : KEY_MISSING;
    bus.message_unref(m);
    return found;
}

static void dismiss(Ring *r, const char *prompt) {
    void *m = method(r, prompt, PROMPT, "Dismiss");
    if (!m) return;
    bus.connection_send(r->conn, m, NULL);
    bus.message_unref(m);
    bus.connection_read_write(r->conn, 0);
}

// Shows the desktop's own box and waits for the person. Its last word can come before the answer to the call.
static int show_prompt(Ring *r, const char *prompt) {
    const char *no_window = "";
    uint32_t serial = 0, no = 1;
    Iter at;
    bus.bus_add_match(r->conn, "type='signal',interface='" PROMPT "',member='Completed'", NULL);
    void *m = method(r, prompt, PROMPT, "Prompt");
    if (!m) return KEY_LOCKED;
    bus.message_iter_init_append(m, &at);
    bus.message_iter_append_basic(&at, 's', &no_window);
    bus.connection_send(r->conn, m, &serial);
    bus.message_unref(m);
    while ((m = next(r->conn, r->out, INT64_MAX))) {
        const char *sender = bus.message_get_sender(m);
        bool over = bus.message_is_signal(m, PROMPT, "Completed") && same(sender, r->owner) && same(bus.message_get_path(m), prompt);
        bool broken = ended(m, r->owner) ||
            (bus.message_get_type(m) == 3 && bus.message_get_reply_serial(m) == serial && (same(sender, r->owner) || same(sender, BUS)));
        if (over && bus.message_iter_init(m, &at) && bus.message_iter_get_arg_type(&at) == 'b') bus.message_iter_get_basic(&at, &no);
        bus.message_unref(m);
        if (over) return no ? KEY_REFUSED : 0;
        if (broken) return KEY_LOCKED;
    }
    if (!called_off(r->out)) return KEY_LOCKED;
    dismiss(r, prompt);
    return KEY_CALLED_OFF;
}

static int unlock(Ring *r, const char *item) {
    char prompt[512], open[512];
    Iter at, list;
    void *m = method(r, SECRETS_PATH, SERVICE, "Unlock");
    if (!m) return KEY_LOCKED;
    bus.message_iter_init_append(m, &at);
    bus.message_iter_open_container(&at, 'a', "o", &list);
    bus.message_iter_append_basic(&list, 'o', &item);
    bus.message_iter_close_container(&at, &list);
    if (!(m = call(r->conn, r->out, m, r->owner))) return KEY_LOCKED;
    int result = KEY_LOCKED;
    bool asks = false;
    if (bus.message_iter_init(m, &at)) {
        if (first_path(&at, open, sizeof open)) result = 0;
        asks = path_at(&at, prompt, sizeof prompt);
    }
    bus.message_unref(m);
    return asks ? show_prompt(r, prompt) : result;
}

// (oayays): the session, what the way of sending needs, the secret, its kind.
static int read_secret(Ring *r, const char *item, const char *session, uint8_t *key, size_t room) {
    Iter at, secret, bytes;
    void *m = method(r, item, ITEM, "GetSecret");
    if (!m) return KEY_LOCKED;
    bus.message_iter_init_append(m, &at);
    bus.message_iter_append_basic(&at, 'o', &session);
    if (!(m = call(r->conn, r->out, m, r->owner))) return KEY_LOCKED;
    int size = 0;
    if (bus.message_iter_init(m, &at) && bus.message_iter_get_arg_type(&at) == 'r') {
        bus.message_iter_recurse(&at, &secret);
        bus.message_iter_next(&secret);
        bus.message_iter_next(&secret);
        if (bus.message_iter_get_arg_type(&secret) == 'a') {
            uint8_t *there = NULL;
            bus.message_iter_recurse(&secret, &bytes);
            if (bus.message_iter_get_arg_type(&bytes) == 'y') bus.message_iter_get_fixed_array(&bytes, &there, &size);
            if (size > 0 && (size_t)size <= room) memcpy(key, there, (size_t)size);
            // The library frees the message as it is.
            if (size > 0) explicit_bzero(there, (size_t)size);
        }
    }
    bus.message_unref(m);
    return size > 0 && (size_t)size <= room ? size : KEY_MISSING;
}

int bloodia_browser_key(int out, const char *service, const char *account, const char *application, uint8_t *key, size_t room) {
    (void)service;
    (void)account;
    Ring r;
    char session[512], item[512];
    int result = KEY_MISSING;
    // Nothing is touched for a question that was off before it began.
    if (called_off(out)) return KEY_CALLED_OFF;
    if (enter(&r, out, SECRETS) && open_session(&r, session, sizeof session)) {
        // The names Chromium has given it, the newest first.
        static const char *const schemas[] = {"chrome_libsecret_os_crypt_password_v2", "chrome_libsecret_os_crypt_password", NULL};
        for (size_t i = 0; result == KEY_MISSING && i < 3; i++) result = search(&r, application, schemas[i], item, sizeof item);
        if (result == 0) result = unlock(&r, item) ?: 1;
        if (result == 1) result = read_secret(&r, item, session, key, room);
    }
    leave(&r);
    return called_off(out) ? KEY_CALLED_OFF : result;
}

int bloodia_keeps_keys(int out) {
    char line[8192] = "";
    int fd = open("/proc/self/cmdline", O_RDONLY | O_CLOEXEC);
    ssize_t n = fd < 0 ? 0 : read(fd, line, sizeof line - 1);
    if (fd >= 0) close(fd);
    // A profile that is thrown away has the engine leave the keyring alone (see `start.sh`).
    for (ssize_t i = 0; i < n; i += (ssize_t)strlen(line + i) + 1) if (!strcmp(line + i, "--password-store=basic")) return 0;
    // On KDE the engine asks for KDE's wallet and nothing else, on every other desktop for this keyring.
    static const char *const kde[] = {"org.kde.kwalletd6", "org.kde.kwalletd5"}, *const others[] = {SECRETS};
    const char *desktop = getenv("XDG_CURRENT_DESKTOP");
    bool is_kde = desktop && strstr(desktop, "KDE"), there = false;
    for (size_t i = 0; !there && i < (is_kde ? 2 : 1); i++) {
        Ring r;
        there = enter(&r, out, is_kde ? kde[i] : others[i]);
        leave(&r);
    }
    return there;
}
