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

void bloodia_wake_after(uint64_t ms) {
    [timer invalidate];
    timer = [NSTimer timerWithTimeInterval:ms / 1000.0 repeats:NO block:^(NSTimer *fired) { drain(); }];
    [NSRunLoop.mainRunLoop addTimer:timer forMode:NSRunLoopCommonModes];
}
