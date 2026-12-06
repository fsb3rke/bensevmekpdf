#ifdef __APPLE__

#import <Cocoa/Cocoa.h>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace fs = std::filesystem;

namespace ui::mac_dialog {

std::vector<fs::path> open_pdfs(const std::string& title, bool allow_multiple) {
    std::vector<fs::path> results;
    @autoreleasepool {
        NSOpenPanel* panel = [NSOpenPanel openPanel];
        [panel setTitle:[NSString stringWithUTF8String:title.c_str()]];
        [panel setCanChooseFiles:YES];
        [panel setCanChooseDirectories:NO];
        [panel setAllowsMultipleSelection:(allow_multiple ? YES : NO)];
        [panel setAllowedFileTypes:@[@"pdf"]];

        if ([panel runModal] == NSModalResponseOK) {
            for (NSURL* url in [panel URLs]) {
                if ([url isFileURL] && [url path] != nil) {
                    results.push_back(fs::u8path([[url path] UTF8String]));
                }
            }
        }
    }
    return results;
}

std::optional<fs::path> save_pdf(const std::string& title, const fs::path& default_path) {
    @autoreleasepool {
        NSSavePanel* panel = [NSSavePanel savePanel];
        [panel setTitle:[NSString stringWithUTF8String:title.c_str()]];
        [panel setAllowedFileTypes:@[@"pdf"]];
        [panel setCanCreateDirectories:YES];

        if (!default_path.empty()) {
            const fs::path parent = default_path.parent_path();
            if (!parent.empty() && fs::exists(parent)) {
                NSString* dir_str = [NSString stringWithUTF8String:parent.u8string().c_str()];
                [panel setDirectoryURL:[NSURL fileURLWithPath:dir_str isDirectory:YES]];
            }
            const fs::path fname = default_path.filename();
            if (!fname.empty()) {
                NSString* name_str = [NSString stringWithUTF8String:fname.u8string().c_str()];
                [panel setNameFieldStringValue:name_str];
            }
        }

        if ([panel runModal] == NSModalResponseOK) {
            NSURL* url = [panel URL];
            if (url != nil && [url isFileURL] && [url path] != nil) {
                return fs::u8path([[url path] UTF8String]);
            }
        }
    }
    return std::nullopt;
}

} // namespace ui::mac_dialog

#endif
