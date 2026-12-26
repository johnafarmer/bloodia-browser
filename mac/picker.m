#include "bridge.h"
#import <UniformTypeIdentifiers/UniformTypeIdentifiers.h>

// The picker that is open, as a sheet on one of Bloodia's windows.
static NSOpenPanel *sheet;

// Has the person pick a picture, or a folder. The answer is one notice, whatever ends the sheet.
void bloodia_ask_file(uint64_t ident, bool folder) {
    NSOpenPanel *panel = [NSOpenPanel openPanel];
    if (!folder) panel.allowedContentTypes = @[ UTTypeJPEG, UTTypePNG, UTTypeWebP, UTTypeGIF ];
    panel.allowsMultipleSelection = NO;
    panel.canChooseFiles = !folder;
    panel.canChooseDirectories = folder;
    panel.canCreateDirectories = folder;
    if (folder) panel.prompt = @"Choose";
    void (^answer)(NSModalResponse) = ^(NSModalResponse response) {
        NSString *path = response == NSModalResponseOK ? sheet.URL.path : nil;
        sheet = nil;
        tell((Notice){.kind = NoticeFilePicked, .flags = path != nil, .value = folder, .window = ident}, path ? utf8(path) : nil);
    };
    NSWindow *window = windowNumbered(ident).window;
    if (!window) return answer(NSModalResponseCancel);
    sheet = panel;
    [panel beginSheetModalForWindow:window completionHandler:answer];
}

void closePicker(NSWindow *window) {
    NSWindow *parent = sheet.sheetParent;
    if (parent && (!window || parent == window)) [parent endSheet:sheet returnCode:NSModalResponseCancel];
}
