#include "bridge.h"

// The window's own color behind the engine's pages, where they have drawn nothing yet.
static NSColor *color;

NSColor *pageGround(void) { return color; }

// It lies behind every page, until its first frame.
void bloodia_page_color(uint32_t rgb) {
    static uint32_t given;
    if (color && rgb == given) return;
    given = rgb;
    color = [NSColor colorWithSRGBRed:(rgb >> 16) / 255.0 green:(rgb >> 8 & 255) / 255.0 blue:(rgb & 255) / 255.0 alpha:1];
    colorPages();
    colorViews();
}

CALayer *pageLayer(ArdiaCoreTab *tab) {
    for (NSView *view in tab.view.subviews) if ([NSClassFromString(@"ArdiaCorePageView") isPageView:view]) return view.layer;
    return nil;
}

// The engine colors the layer as the page says. A page that says nothing, such as one that only paints a gradient, gets
// white, and nothing at all while it is new. It shows where the page is larger than what it has drawn.
id layGround(ArdiaCoreTab *tab, id laid) {
    CALayer *layer = pageLayer(tab);
    CGColorRef said = layer.backgroundColor;
    bool white = true;
    for (size_t i = 0; i < CGColorGetNumberOfComponents(said); i++) white = white && CGColorGetComponents(said)[i] >= 1;
    if (said && CGColorGetAlpha(said) > 0 && !white && ![laid isEqual:(__bridge id)said]) return laid;
    [CATransaction begin];
    CATransaction.disableActions = YES;
    layer.backgroundColor = color.CGColor;
    [CATransaction commit];
    return (__bridge id)color.CGColor;
}
