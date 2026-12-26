#include "bridge.h"

static Write run;
static dispatch_queue_t queue;
static NSMutableArray<NSNumber *> *failed;
static NSTimer *timer;

void keepWith(Write with) {
    run = with;
    failed = [NSMutableArray array];
    queue = dispatch_queue_create("bloodia.browser.keep", DISPATCH_QUEUE_SERIAL);
}

// One box after the other, in the order they came. What fails is Blood's to try again, so the next turn hears of it.
void bloodia_save(uint64_t writes) {
    dispatch_async(queue, ^{
        uint64_t bad = run(writes);
        if (!bad) return;
        @synchronized(failed) { [failed addObject:@(bad)]; }
        dispatch_async(dispatch_get_main_queue(), ^{ drain(); });
    });
}

uint64_t bloodia_unsaved(bool wait) {
    if (wait) dispatch_sync(queue, ^{});
    @synchronized(failed) {
        uint64_t bad = [failed.firstObject unsignedLongLongValue];
        if (bad) [failed removeObjectAtIndex:0];
        return bad;
    }
}

// One long piece of work at a time, on a queue of its own, so that no window and no write waits for it.
static dispatch_queue_t worker;

void bloodia_work(void (*how)(uint64_t work), uint64_t work) {
    if (!worker) worker = dispatch_queue_create("bloodia.browser.work", dispatch_queue_attr_make_with_qos_class(DISPATCH_QUEUE_SERIAL, QOS_CLASS_USER_INITIATED, 0));
    dispatch_async(worker, ^{
        how(work);
        dispatch_async(dispatch_get_main_queue(), ^{ tell((Notice){.kind = NoticeWorked, .value = work}, nil); });
    });
}

void bloodia_finish_work(void) {
    if (worker) dispatch_sync(worker, ^{});
}

void bloodia_wake_after(uint64_t ms) {
    [timer invalidate];
    timer = [NSTimer timerWithTimeInterval:ms / 1000.0 repeats:NO block:^(NSTimer *fired) { drain(); }];
    [NSRunLoop.mainRunLoop addTimer:timer forMode:NSRunLoopCommonModes];
}
