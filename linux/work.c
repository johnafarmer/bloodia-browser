// One long piece of work at a time, on a thread of its own, so that no window waits for it.
#define _GNU_SOURCE
#include <fcntl.h>
#include <pthread.h>
#include <signal.h>
#include <stdbool.h>
#include <stdint.h>
#include <unistd.h>

typedef void (*Run)(uint64_t work);

// A Blood library's threads announce themselves. A test program has no such calls.
extern int32_t blood_thread_enter(void) __attribute__((weak));
extern void blood_thread_leave(void) __attribute__((weak));

static pthread_t thread;
static Run run;
static uint64_t given;
// The pipe that closes when the work is done. The window's thread reads `ends[0]`.
static int ends[2] = {-1, -1};

static void *work(void *unused) {
    (void)unused;
    if (blood_thread_enter) blood_thread_enter();
    run(given);
    if (blood_thread_leave) blood_thread_leave();
    close(ends[1]);
    return NULL;
}

// Has `how(what)` run. Returns the descriptor that becomes readable when it is done, or -1 when it cannot run.
int32_t bloodia_work_start(Run how, uint64_t what) {
    if (ends[0] >= 0 || pipe2(ends, O_CLOEXEC) != 0) return -1;
    run = how;
    given = what;
    // Signals stay with the engine's threads.
    sigset_t all, before;
    sigfillset(&all);
    pthread_sigmask(SIG_SETMASK, &all, &before);
    bool started = pthread_create(&thread, NULL, work, NULL) == 0;
    pthread_sigmask(SIG_SETMASK, &before, NULL);
    if (started) return ends[0];
    close(ends[0]);
    close(ends[1]);
    return ends[0] = -1;
}

// Waits for the end of the work, and makes room for more.
void bloodia_work_finish(void) {
    if (ends[0] < 0) return;
    pthread_join(thread, NULL);
    close(ends[0]);
    ends[0] = -1;
}
