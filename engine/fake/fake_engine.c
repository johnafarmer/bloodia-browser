// A stand-in for Ardia's engine, for tests: the same C table, a queue in place of Chromium's loop, and a log of what the app asked.
// Its struct is written out from the engine's header on purpose, so a mistake in table.blood shows here.
#include <stdint.h>
#include <stdio.h>
#include <string.h>

typedef void (*Reply)(void *context, const char *json);
typedef void (*Ask)(void *context, const char *json, Reply answer, void *answer_context);
typedef void (*Task)(void *context);
typedef void (*Sink)(void *context, const char *topic, const char *json);
typedef void (*FdReady)(void *context, int32_t fd, uint32_t ready);

typedef struct { uint32_t size, kind; const char *name; void *nativeDisplay; } Display;
typedef struct { uint32_t size, kind; uint64_t windowHandle; void *nativeDisplay, *nativeSurface, *nativeShellSurface, *nativeToplevel; } Surface;
typedef struct {
    uint32_t version, size;
    void (*setEventSink)(Sink sink, void *context);
    void (*hostCall)(const char *verb, const char *args, uint64_t window, Reply reply, void *context);
    void (*engineCall)(const char *name, const char *profile, const char *args, Reply reply, void *context);
    const char *(*testGateRefusal)(void);
    int32_t (*postTask)(uint64_t delay, Task task, void *context);
    uint64_t (*watchFd)(int32_t fd, uint32_t interest, FdReady ready, void *context);
    void (*unwatchFd)(uint64_t watch);
    const Display *(*display)(void);
    int32_t (*attachWindow)(const Surface *surface);
    void (*detachWindow)(uint64_t window);
    void (*setQuestionHandler)(Ask ask, void *context);
    void (*setDisplayDispatch)(Task dispatch, void *context);
} Table;
_Static_assert(sizeof(Table) == 104 && sizeof(Display) == 24 && sizeof(Surface) == 48, "the engine's v2 layout");

enum { MAX_TASKS = 64, MAX_WATCHES = 8, MAX_RULES = 8, MAX_HELD = 32 };
static char log_text[65536];
static const char *reply_json;
static struct { Task run; void *context; } tasks[MAX_TASKS];
static uint32_t task_count;
static struct { FdReady ready; void *context; int32_t fd; } watches[MAX_WATCHES];
// How calls whose text holds `call` are answered.
static struct { char call[64], reply[256], topic[32], event[512]; int held; } rules[MAX_RULES];
static struct { Reply run; void *context; const char *json; } held[MAX_HELD];
static uint32_t held_count;
static Sink sink;
static void *sink_context;
static Display shown;
static Task dispatch;
static void *dispatch_context;
static Ask ask;
static void *ask_context;

#define LOG(...) snprintf(log_text + strlen(log_text), sizeof log_text - strlen(log_text), __VA_ARGS__)

void fake_engine_emit(const char *topic, const char *json) { if (sink) sink(sink_context, topic, json); }

static int rule_for(const char *call) {
    int i = 0;
    while (i < MAX_RULES - 1 && rules[i].call[0] && strcmp(rules[i].call, call)) i++;
    snprintf(rules[i].call, sizeof rules[i].call, "%s", call);
    return i;
}
void fake_engine_answer_with(const char *call, const char *reply) {
    int i = rule_for(call);
    snprintf(rules[i].reply, sizeof rules[i].reply, "%s", reply);
}
void fake_engine_hold(const char *call) { rules[rule_for(call)].held = 1; }
void fake_engine_emit_during(const char *call, const char *topic, const char *json) {
    int i = rule_for(call);
    snprintf(rules[i].topic, sizeof rules[i].topic, "%s", topic);
    snprintf(rules[i].event, sizeof rules[i].event, "%s", json);
}

static int names(const char *call, const char *verb, const char *args) {
    char method[96], op[96];
    snprintf(method, sizeof method, "\"method\":\"%s\"", call);
    snprintf(op, sizeof op, "\"op\":\"%s\"", call);
    return !strcmp(call, verb) || strstr(args, method) || strstr(args, op);
}
static void answer_call(const char *verb, const char *args, Reply reply, void *context) {
    const char *json = reply_json;
    int hold = 0;
    for (int i = 0; i < MAX_RULES && rules[i].call[0]; i++) {
        if (!names(rules[i].call, verb, args)) continue;
        if (rules[i].topic[0]) {
            char topic[sizeof rules[i].topic];
            strcpy(topic, rules[i].topic);
            rules[i].topic[0] = 0;
            fake_engine_emit(topic, rules[i].event);
        }
        if (rules[i].reply[0]) json = rules[i].reply;
        hold |= rules[i].held;
    }
    if (!reply) return;
    if (hold && held_count < MAX_HELD) {
        held[held_count].run = reply;
        held[held_count].context = context;
        held[held_count++].json = json;
    } else reply(context, json);
}
uint32_t fake_engine_release(void) {
    uint32_t n = held_count;
    held_count = 0;
    for (int i = 0; i < MAX_RULES; i++) rules[i].held = 0;
    for (uint32_t i = 0; i < n; i++) held[i].run(held[i].context, held[i].json);
    return n;
}
static void host_call(const char *verb, const char *args, uint64_t window, Reply reply, void *context) {
    LOG("%s %s %llu\n", verb, args, (unsigned long long)window);
    answer_call(verb, args, reply, context);
}
static void engine_call(const char *name, const char *profile, const char *args, Reply reply, void *context) {
    LOG("%s %s %s\n", name, args, profile);
    answer_call(name, args, reply, context);
}
static void set_event_sink(Sink s, void *context) {
    sink = s;
    sink_context = context;
    LOG("events %s\n", sink ? "on" : "off");
}
static int32_t post_task(uint64_t delay, Task task, void *context) {
    (void)delay;
    if (task_count == MAX_TASKS) return 4;
    tasks[task_count].run = task;
    tasks[task_count++].context = context;
    return 0;
}
static uint64_t watch_fd(int32_t fd, uint32_t interest, FdReady ready, void *context) {
    if (fd < 0 || interest != 1 || !ready) return 0;
    for (uint32_t i = 0; i < MAX_WATCHES; i++) {
        if (watches[i].ready) continue;
        watches[i].ready = ready; watches[i].context = context; watches[i].fd = fd;
        return 7 + i;
    }
    return 0;
}
static void unwatch_fd(uint64_t id) {
    LOG("unwatch %llu\n", (unsigned long long)id);
    if (id >= 7 && id < 7 + MAX_WATCHES) watches[id - 7].ready = NULL;
}
static const Display *display(void) { return &shown; }
static void set_dispatch(Task task, void *context) {
    dispatch = task;
    dispatch_context = context;
}
static void set_questions(Ask handler, void *context) {
    ask = handler;
    ask_context = context;
    LOG("questions %s\n", ask ? "on" : "off");
}
static void answer(void *context, const char *json) {
    int *result = context;
    *result = *result != -1 ? -2 : !strcmp(json, "true") ? 1 : !strcmp(json, "false") ? 0 : -2;
    LOG("answer %s\n", json);
}
int32_t fake_engine_ask(const char *json) {
    int result = -1;
    if (ask) ask(ask_context, json, answer, &result);
    return result;
}
static int32_t attach_window(const Surface *s) {
    if (s->kind == 3 && (s->nativeDisplay != shown.nativeDisplay || (uintptr_t)s->nativeSurface != s->windowHandle ||
                         !s->nativeShellSurface || !s->nativeToplevel)) return 2;
    LOG("attach %u %u %llu\n", s->size, s->kind, (unsigned long long)s->windowHandle);
    return s->windowHandle ? 0 : 2;
}
static void detach_window(uint64_t window) { LOG("detach %llu\n", (unsigned long long)window); }

static Table table;

uint64_t fake_engine_reset(uint32_t version, uint32_t size, uint32_t display_kind, const char *reply) {
    log_text[0] = 0;
    task_count = held_count = 0;
    ask = NULL;
    sink = NULL;
    memset(rules, 0, sizeof rules);
    memset(watches, 0, sizeof watches);
    set_dispatch(NULL, NULL);
    static char kept[256];
    snprintf(kept, sizeof kept, "%s", reply);
    reply_json = kept;
    shown = (Display){ sizeof(Display), display_kind, ":0", NULL };
    table = (Table){ .version = version, .size = size, .setEventSink = set_event_sink, .hostCall = host_call, .engineCall = engine_call, .postTask = post_task, .watchFd = watch_fd,
        .unwatchFd = unwatch_fd, .display = display, .attachWindow = attach_window, .detachWindow = detach_window,
        .setQuestionHandler = set_questions };
    return (uint64_t)(uintptr_t)&table;
}
void fake_engine_share_display(uint64_t display) {
    shown.nativeDisplay = (void *)(uintptr_t)display;
    table.setDisplayDispatch = set_dispatch;
}
void fake_engine_dispatch(void) { if (dispatch) dispatch(dispatch_context); }
void fake_engine_drop_host_call(void) { table.hostCall = NULL; }
uint32_t fake_engine_turn(void) {
    uint32_t n = task_count;
    for (uint32_t i = 0; i < n; i++) tasks[i].run(tasks[i].context);
    memmove(tasks, tasks + n, (task_count - n) * sizeof tasks[0]);
    task_count -= n;
    return n;
}
void fake_engine_make_readable(void) {
    for (uint32_t i = 0; i < MAX_WATCHES; i++) if (watches[i].ready) watches[i].ready(watches[i].context, watches[i].fd, 1);
}
const char *fake_engine_log(void) { return log_text; }
void fake_engine_clear(void) { log_text[0] = 0; }
