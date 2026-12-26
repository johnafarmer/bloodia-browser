#include "bridge.h"
#include <objc/runtime.h>

static __weak NSView *asked;
static NSWindow *named;

// The engine opens a page's right-click menu only when the page's view lies in a window the engine made. Bloodia's pages lie
// in Blood's window. So for one question the view names the engine's own window, which lies unseen over the page. The
// menu still opens at the pointer: for that the engine asks another view, the one that draws the page.
void nameOwner(NSView *view, NSWindow *owner) {
    static dispatch_once_t once;
    dispatch_once(&once, ^{
        // Should the engine rename the class, pages have no menu.
        Class page = NSClassFromString(@"WebContentsViewCocoa");
        if (!page) return;
        SEL window = @selector(window);
        NSWindow *(*real)(id, SEL) = (NSWindow *(*)(id, SEL))class_getMethodImplementation(page, window);
        class_addMethod(page, window, imp_implementationWithBlock(^NSWindow *(NSView *each) {
            if (each != asked) return real(each, window);
            asked = nil;
            return named;
        }), "@@:");
    });
    asked = view;
    named = owner;
    dispatch_async(dispatch_get_main_queue(), ^{
        asked = nil;
        named = nil;
    });
}
