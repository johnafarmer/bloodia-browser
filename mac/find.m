#include "bridge.h"

// Finding words in a page. The engine tells the count to the page's delegate, more than once while it still searches.
@implementation BloodiaPage (Find)
- (void)tab:(id)tab didFindMatches:(int)count active:(int)active final:(BOOL)final {
    tell((Notice){.kind = NoticeFound, .page = self.ident, .value = MAX(count, 0), .flags = MAX(active, 0), .window = final}, nil);
}
@end

void bloodia_find(uint64_t page, const uint8_t *words, size_t length, bool forward) {
    [pageNumbered(page).tab find:text(words, length) forward:forward];
}

void bloodia_stop_finding(uint64_t page) { [pageNumbered(page).tab stopFinding]; }
