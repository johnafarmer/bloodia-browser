#include "bridge.h"

// The windows the engine asked for, each with the pages in it, the first one first. They stay unseen until one of Blood's
// takes over.
static NSMapTable<ArdiaCoreWindow *, NSMutableArray<ArdiaCoreTab *> *> *asked;

// Chromium needs an owner for its tabs, and puts a page's own dialogs over it. So it lies unseen over the page, and every
// click goes through it.
ArdiaCoreWindow *unseenOwner(NSRect frame) {
    ArdiaCoreWindow *owner = [[NSClassFromString(@"ArdiaCoreWindow") alloc] initWithContentRect:frame];
    owner.delegate = [BloodiaTabs shared];
    owner.window.alphaValue = 0;
    owner.window.ignoresMouseEvents = YES;
    owner.window.excludedFromWindowsMenu = YES;
    return owner;
}

ArdiaCoreWindow *askedWindow(void) {
    if (!asked) asked = [NSMapTable strongToStrongObjectsMapTable];
    ArdiaCoreWindow *owner = unseenOwner(NSMakeRect(0, 0, 800, 600));
    [asked setObject:[NSMutableArray array] forKey:owner];
    return owner;
}

bool wasAsked(ArdiaCoreWindow *owner) { return [asked objectForKey:owner]; }

bool isFirstIn(ArdiaCoreWindow *owner, ArdiaCoreTab *tab) {
    NSMutableArray *waiting = [asked objectForKey:owner];
    [waiting addObject:tab];
    return waiting.count == 1;
}

ArdiaCoreWindow *takeAsked(ArdiaCoreTab *tab) {
    ArdiaCoreWindow *found = nil;
    for (ArdiaCoreWindow *owner in asked) if ([asked objectForKey:owner].firstObject == tab) found = owner;
    // The table may be all that holds the window, and the loop's own variable does not.
    if (found) [asked removeObjectForKey:found];
    return found;
}

ArdiaCoreTab *leaveAsked(ArdiaCoreWindow *owner, ArdiaCoreTab *tab) {
    NSMutableArray<ArdiaCoreTab *> *waiting = [asked objectForKey:owner];
    if (![waiting containsObject:tab]) return nil;
    bool first = waiting.firstObject == tab;
    [waiting removeObject:tab];
    if (waiting.count) return first ? waiting.firstObject : nil;
    dispatch_async(dispatch_get_main_queue(), ^{ [owner close]; });
    [asked removeObjectForKey:owner];
    return nil;
}

void forgetAsked(void) { asked = nil; }
