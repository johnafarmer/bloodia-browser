#include "bridge.h"

// The system's own light or dark and less motion. Blood's windows are told theirs, so the app's appearance stays the system's.
static uint32_t look(void) {
    NSAppearanceName name = [NSApp.effectiveAppearance bestMatchFromAppearancesWithNames:@[ NSAppearanceNameAqua, NSAppearanceNameDarkAqua ]];
    return ([name isEqualToString:NSAppearanceNameAqua] ? 1 : 0)
         | (NSWorkspace.sharedWorkspace.accessibilityDisplayShouldReduceMotion ? 2 : 0);
}

@interface BloodiaLook : NSObject
@end

@implementation BloodiaLook
// It comes on any thread.
- (void)powerChanged {
    dispatch_async(dispatch_get_main_queue(), ^{ tell((Notice){.kind = NoticePower, .flags = NSProcessInfo.processInfo.lowPowerModeEnabled}, nil); });
}
- (void)changed { tell((Notice){.kind = NoticeLook, .flags = look()}, nil); }
- (void)observeValueForKeyPath:(NSString *)path ofObject:(id)object change:(NSDictionary *)change context:(void *)context {
    [self changed];
}
@end

static BloodiaLook *watcher;

uint32_t bloodia_look(void) {
    if (!watcher) {
        watcher = [BloodiaLook new];
        [NSApp addObserver:watcher forKeyPath:@"effectiveAppearance" options:0 context:NULL];
        [NSWorkspace.sharedWorkspace.notificationCenter addObserver:watcher selector:@selector(changed)
            name:NSWorkspaceAccessibilityDisplayOptionsDidChangeNotification object:nil];
        [NSNotificationCenter.defaultCenter addObserver:watcher selector:@selector(powerChanged)
            name:NSProcessInfoPowerStateDidChangeNotification object:nil];
    }
    return look();
}

bool bloodia_low_power(void) { return NSProcessInfo.processInfo.lowPowerModeEnabled; }

void forgetLook(void) {
    if (!watcher) return;
    [NSApp removeObserver:watcher forKeyPath:@"effectiveAppearance"];
    [NSWorkspace.sharedWorkspace.notificationCenter removeObserver:watcher];
    [NSNotificationCenter.defaultCenter removeObserver:watcher];
    watcher = nil;
}

// `tools/mac-app` puts a copy of `look/` there.
const char *bloodia_resources(void) { return NSBundle.mainBundle.resourcePath.fileSystemRepresentation; }
