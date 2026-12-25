// One thread that writes the session, so that a slow disk never holds up a window. It takes one write after the other,
// in the order they were given. Blood's own tasks end with the call that starts them, and this one spans many.
#include <pthread.h>
#include <signal.h>
#include <stdint.h>
#include <stdlib.h>

typedef int32_t (*Run)(uint64_t write);
typedef struct Job { uint64_t write; struct Job *next; } Job;
typedef struct { Job *first, *last; } Line;

// A Blood library's threads announce themselves. A test program has no such calls.
extern int32_t blood_thread_enter(void) __attribute__((weak));
extern void blood_thread_leave(void) __attribute__((weak));

static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t more = PTHREAD_COND_INITIALIZER;
static pthread_t thread;
static int started, finishing;
static Run run;
static Line waiting, failed;

static void put(Line *line, Job *job) {
    job->next = NULL;
    if (line->last) line->last->next = job; else line->first = job;
    line->last = job;
}
static Job *take(Line *line) {
    Job *job = line->first;
    if (job && !(line->first = job->next)) line->last = NULL;
    return job;
}
// Without the lock held.
static void write_one(Job *job) {
    if (run(job->write)) { free(job); return; }
    pthread_mutex_lock(&lock);
    put(&failed, job);
    pthread_mutex_unlock(&lock);
}
static void *work(void *unused) {
    (void)unused;
    if (blood_thread_enter) blood_thread_enter();
    for (;;) {
        pthread_mutex_lock(&lock);
        while (!waiting.first && !finishing) pthread_cond_wait(&more, &lock);
        Job *job = take(&waiting);
        pthread_mutex_unlock(&lock);
        if (!job) break;
        write_one(job);
    }
    if (blood_thread_leave) blood_thread_leave();
    return NULL;
}

// `how` returns nonzero when it wrote, and is then done with the write.
void bloodia_writer_add(Run how, uint64_t write) {
    Job *job = malloc(sizeof *job);
    if (!job) abort();
    job->write = write;
    run = how;
    if (!started) {
        // Signals stay with the engine's threads.
        sigset_t all, before;
        sigfillset(&all);
        pthread_sigmask(SIG_SETMASK, &all, &before);
        started = pthread_create(&thread, NULL, work, NULL) == 0;
        pthread_sigmask(SIG_SETMASK, &before, NULL);
        if (!started) { write_one(job); return; }
    }
    pthread_mutex_lock(&lock);
    put(&waiting, job);
    pthread_cond_signal(&more);
    pthread_mutex_unlock(&lock);
}
// The oldest write that did not work, or 0.
uint64_t bloodia_writer_failed(void) {
    pthread_mutex_lock(&lock);
    Job *job = take(&failed);
    pthread_mutex_unlock(&lock);
    uint64_t write = job ? job->write : 0;
    free(job);
    return write;
}
// Returns once every write was tried and the thread is gone.
void bloodia_writer_finish(void) {
    if (!started) return;
    pthread_mutex_lock(&lock);
    finishing = 1;
    pthread_cond_signal(&more);
    pthread_mutex_unlock(&lock);
    pthread_join(thread, NULL);
    started = finishing = 0;
}
