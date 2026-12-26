// Opens a file with the desktop's own app for it, and shows one in its folder. Each is done by the desktop's tools, on a
// thread that waits for them: some stay as long as the app they start. No shell sees the path.
#define _GNU_SOURCE
#include <pthread.h>
#include <spawn.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>

extern char **environ;

typedef struct { bool show; char path[]; } Job;

static bool run(char *const *words) {
    posix_spawnattr_t how;
    pid_t child;
    int status = 0;
    posix_spawnattr_init(&how);
    // The app outlives Bloodia, and a key pressed in a terminal is not for it.
    posix_spawnattr_setflags(&how, POSIX_SPAWN_SETSID);
    bool ran = posix_spawnp(&child, words[0], NULL, &how, words, environ) == 0;
    posix_spawnattr_destroy(&how);
    return ran && waitpid(child, &status, 0) == child && WIFEXITED(status) && WEXITSTATUS(status) == 0;
}

// "array:string:file:///a%20b". Everything but plain letters is written as a number, so that no comma ends the item early.
static char *as_item(const char *path) {
    static const char start[] = "array:string:file://";
    char *item = malloc(sizeof start + 3 * strlen(path)), *to = item;
    if (!item) return NULL;
    to = stpcpy(to, start);
    for (const unsigned char *c = (const unsigned char *)path; *c; c++) {
        bool plain = (*c >= 'a' && *c <= 'z') || (*c >= 'A' && *c <= 'Z') || (*c >= '0' && *c <= '9') || strchr("-_.~/", *c);
        to += sprintf(to, plain ? "%c" : "%%%02X", *c);
    }
    return item;
}

static void *work(void *given) {
    Job *job = given;
    bool done = false;
    if (job->show) {
        char *item = as_item(job->path);
        done = item && run((char *[]){"dbus-send", "--session", "--print-reply=literal", "--reply-timeout=5000",
            "--dest=org.freedesktop.FileManager1", "/org/freedesktop/FileManager1", "org.freedesktop.FileManager1.ShowItems",
            item, "string:", NULL});
        free(item);
        // Without a file manager that can point at the file, its folder opens.
        char *slash = strrchr(job->path, '/');
        slash[slash == job->path] = 0;
    }
    if (!done) run((char *[]){"xdg-open", job->path, NULL});
    free(job);
    return NULL;
}

static void start(const char *path, bool show) {
    if (path[0] != '/') return;
    size_t size = strlen(path) + 1;
    Job *job = malloc(sizeof *job + size);
    if (!job) return;
    job->show = show;
    memcpy(job->path, path, size);
    pthread_t thread;
    if (pthread_create(&thread, NULL, work, job)) free(job);
    else pthread_detach(thread);
}

void bloodia_open_file(const char *path) { start(path, false); }
void bloodia_show_file(const char *path) { start(path, true); }
