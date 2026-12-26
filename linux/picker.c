// The desktop's own file picker, asked for over D-Bus from its portal. A thread does the asking and may take as long as the
// person does. It tells the window's thread through a pipe, and stops when the pipe has no reader any more: closing that end
// is how a window calls its picker off, at any moment and without waiting.
#define _GNU_SOURCE
#include "calls.h"
#include <errno.h>
#include <fcntl.h>

#define CHOOSER "org.freedesktop.portal.FileChooser"
#define REQUEST "org.freedesktop.portal.Request"

// What `bloodia_picker_read` returns, and the first byte in the pipe. After `Picked` the file's address follows.
enum { Waiting, Picked, CalledOff, Failed };

// A path is at most 4096 bytes long, and each may be written as three.
#define MOST (3 * 4096 + 64)

typedef struct {
    int out;
    uint64_t parent; // the X11 window the picker belongs to, or 0
    bool folder;     // a folder is wanted, not a picture
    char where[];    // the bus
} Job;

// Pictures only: a(sa(us)), one named group of kinds of file.
static void add_filters(Iter *options) {
    static const char *kinds[] = {"image/jpeg", "image/png", "image/webp", "image/gif"};
    const char *key = "filters", *name = "Pictures";
    uint32_t by_mime = 1;
    Iter entry, value, groups, group, list, kind;
    bus.message_iter_open_container(options, 'e', NULL, &entry);
    bus.message_iter_append_basic(&entry, 's', &key);
    bus.message_iter_open_container(&entry, 'v', "a(sa(us))", &value);
    bus.message_iter_open_container(&value, 'a', "(sa(us))", &groups);
    bus.message_iter_open_container(&groups, 'r', NULL, &group);
    bus.message_iter_append_basic(&group, 's', &name);
    bus.message_iter_open_container(&group, 'a', "(us)", &list);
    for (size_t i = 0; i < sizeof kinds / sizeof *kinds; i++) {
        bus.message_iter_open_container(&list, 'r', NULL, &kind);
        bus.message_iter_append_basic(&kind, 'u', &by_mime);
        bus.message_iter_append_basic(&kind, 's', &kinds[i]);
        bus.message_iter_close_container(&list, &kind);
    }
    bus.message_iter_close_container(&group, &list);
    bus.message_iter_close_container(&groups, &group);
    bus.message_iter_close_container(&value, &groups);
    bus.message_iter_close_container(&entry, &value);
    bus.message_iter_close_container(options, &entry);
}

// Folders only. A portal from before it could do that leaves this out of account and shows files.
static void add_directory(Iter *options) {
    const char *key = "directory";
    uint32_t yes = 1;
    Iter entry, value;
    bus.message_iter_open_container(options, 'e', NULL, &entry);
    bus.message_iter_append_basic(&entry, 's', &key);
    bus.message_iter_open_container(&entry, 'v', "b", &value);
    bus.message_iter_append_basic(&value, 'b', &yes);
    bus.message_iter_close_container(&entry, &value);
    bus.message_iter_close_container(options, &entry);
}

static void *open_file(const char *portal, uint64_t parent, bool folder) {
    void *m = bus.message_new_method_call(portal, DESKTOP_PATH, CHOOSER, "OpenFile");
    if (!m) return NULL;
    char window[32] = "";
    if (parent) snprintf(window, sizeof window, "x11:%llx", (unsigned long long)parent);
    const char *owner = window, *title = folder ? "Choose a folder" : "Choose a picture";
    Iter args, options;
    bus.message_iter_init_append(m, &args);
    bus.message_iter_append_basic(&args, 's', &owner);
    bus.message_iter_append_basic(&args, 's', &title);
    bus.message_iter_open_container(&args, 'a', "{sv}", &options);
    if (folder) add_directory(&options);
    else add_filters(&options);
    bus.message_iter_close_container(&args, &options);
    return m;
}

static void tell(int out, uint8_t how, const char *address) {
    if (write(out, &how, 1) != 1) return;
    for (size_t left = strlen(address); left;) {
        ssize_t n = write(out, address, left);
        if (n <= 0) return;
        address += n;
        left -= (size_t)n;
    }
}

// The portal's last word, (ua{sv}): 0 with the files the person chose, 1 when they chose none. GTK's picker says 2 when
// it is closed with Escape, so that means the same here, although the picker may also have broken.
static void pass_on(int out, void *m) {
    Iter at, results;
    uint32_t how;
    if (!bus.message_iter_init(m, &at) || bus.message_iter_get_arg_type(&at) != 'u') return;
    bus.message_iter_get_basic(&at, &how);
    if (how) return tell(out, CalledOff, "");
    if (!bus.message_iter_next(&at) || bus.message_iter_get_arg_type(&at) != 'a') return;
    bus.message_iter_recurse(&at, &results);
    for (; bus.message_iter_get_arg_type(&results) == 'e'; bus.message_iter_next(&results)) {
        Iter entry, value, files;
        const char *key, *address;
        bus.message_iter_recurse(&results, &entry);
        if (!text(&entry, &key) || strcmp(key, "uris") || bus.message_iter_get_arg_type(&entry) != 'v') continue;
        bus.message_iter_recurse(&entry, &value);
        if (bus.message_iter_get_arg_type(&value) != 'a') continue;
        bus.message_iter_recurse(&value, &files);
        if (text(&files, &address) && strlen(address) < MOST) tell(out, Picked, address);
        return;
    }
}

// Waits for the person. `asked` is the portal's answer to the call and names the request.
static void wait_for(void *conn, int out, void *asked, const char *portal) {
    Iter at;
    if (!bus.message_iter_init(asked, &at) || bus.message_iter_get_arg_type(&at) != 'o') return;
    const char *request;
    bus.message_iter_get_basic(&at, &request);
    bool over = false;
    void *m;
    while (!over && (m = next(conn, out, INT64_MAX))) {
        // Only the portal that was asked may say how its request ended.
        if (bus.message_is_signal(m, REQUEST, "Response") && same(bus.message_get_sender(m), portal) && same(bus.message_get_path(m), request)) {
            pass_on(out, m);
            over = true;
        } else over = ended(m, portal);
        bus.message_unref(m);
    }
}

// Closing the pipe without a word in it says that it failed.
static void *pick(void *given) {
    Job *job = given;
    // Not `bus_get_private`: that waits for a silent bus for good.
    void *conn = bus.connection_open_private(job->where, NULL);
    if (conn) {
        bus.connection_set_exit_on_disconnect(conn, 0);
        char portal[256];
        bool found = join(conn, job->out, DESKTOP) && find_owner(conn, job->out, DESKTOP, portal, sizeof portal);
        void *m = found ? open_file(portal, job->parent, job->folder) : NULL;
        if (m && (m = call(conn, job->out, m, portal))) {
            wait_for(conn, job->out, m, portal);
            bus.message_unref(m);
        }
        // The portal puts the picker away when the one who asked leaves the bus.
        bus.connection_close(conn);
        bus.connection_unref(conn);
    }
    close(job->out);
    free(job);
    return NULL;
}

// The rest is the window's thread. The end of the pipe it reads, or -1 while no picker is open, and what came so far.
static int heard = -1;
static char came[MOST + 1];
static size_t length;

void bloodia_picker_close(void) {
    if (heard >= 0) close(heard);
    heard = -1;
}

// Asks for a picture file, or a folder, over the X11 window `parent` or 0. Returns the descriptor to watch, or -1 when there is no way
// to ask or a picker is open already.
int32_t bloodia_picker_open(uint64_t parent, bool folder) {
    static bool loaded;
    char space[64];
    const char *where = bus_address(space, sizeof space);
    if (heard >= 0 || !where || !(loaded = loaded || load())) return -1;
    size_t size = strlen(where) + 1;
    Job *job = malloc(sizeof *job + size);
    int ends[2];
    if (!job || pipe2(ends, O_CLOEXEC) != 0) {
        free(job);
        return -1;
    }
    fcntl(ends[0], F_SETFL, O_NONBLOCK);
    job->out = ends[1];
    job->parent = parent;
    job->folder = folder;
    memcpy(job->where, where, size);
    if (!begin(pick, job)) {
        close(ends[0]);
        close(ends[1]);
        free(job);
        return -1;
    }
    length = 0;
    return heard = ends[0];
}

// Reads what has come. Once this returns anything but `Waiting`, the picker is done and to be closed.
uint32_t bloodia_picker_read(void) {
    while (length < MOST) {
        ssize_t n = read(heard, came + length, MOST - length);
        if (n < 0) return errno == EAGAIN || errno == EINTR ? Waiting : Failed;
        if (n == 0) break;
        length += (size_t)n;
    }
    came[length] = 0;
    return length ? (uint32_t)came[0] : Failed;
}

// The address of the file, once `bloodia_picker_read` returned `Picked`.
const char *bloodia_picker_address(void) { return came + 1; }
