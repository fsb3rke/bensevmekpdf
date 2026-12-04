// Author: fsb3rke
// 04/12/2026

#pragma once

#include <cstddef>
#include <cstdio>
#include <string>
#include <utility>

namespace i18n {

enum class Lang {
    Tr = 0,
    En = 1,
    Count
};

enum class Key {
    // Tabs
    TabMerge,
    TabPageOps,
    TabPermissions,
    TabMetadata,

    // Common & Dialogs
    PasswordOptional,
    BtnClear,
    BtnSaveChanges,
    BtnSelectFile,
    BtnAddFiles,
    DialogOpenPdfTitle,
    DialogSavePdfTitle,
    StatusReady,
    StatusProcessing,
    StatusNoValidPdf,
    StatusCanceled,
    DropOverlayHint,

    // Merge
    MergeEmptyHint,
    MergeAction,
    MergeAddedFmt,
    MergeSavedFmt,

    // Page Ops
    PageOpsEmptyHint,
    PageOpsSelectedFmt,
    PageOpsRangeLabel,
    PageOpsRangeHint,
    PageOpsRefreshCount,
    PageOpsSplitHeader,
    PageOpsSplitDesc,
    PageOpsSplitBtn,
    PageOpsSplitSavedFmt,
    PageOpsRotateHeader,
    PageOpsRotateDesc,
    PageOpsRotateAngle,
    PageOpsRotateBtn,
    PageOpsRotateSavedFmt,
    Rot90Cw,
    Rot90Ccw,
    Rot180,

    // Permissions
    PermEmptyHint,
    PermSelectedFmt,
    PermRescan,
    PermColRule,
    PermColAccess,
    PermAllowed,
    PermRestricted,
    PermActive,
    PermNone,
    PermRowEncryption,
    PermRowPrint,
    PermRowModify,
    PermRowAnnotate,
    PermRowExtract,
    PermRowAssemble,
    PermUnlockBtn,
    PermUnlockedFmt,
    PermLoadedFmt,

    // Metadata
    MetaEmptyHint,
    MetaSelectedFmt,
    MetaColKey,
    MetaColValue,
    MetaNewKeyHint,
    MetaAddFieldBtn,
    MetaSavedFmt,
    MetaLoadedFmt,

    Count
};

class Strings {
public:
    static void set_language(Lang lang);
    static Lang current_language();

    static const char* get(Key key);

    template <typename... Args>
    static std::string format(Key key, Args&&... args) {
        const char* fmt = get(key);
        int needed = std::snprintf(nullptr, 0, fmt, std::forward<Args>(args)...);
        if (needed <= 0) {
            return fmt;
        }
        std::string out(static_cast<size_t>(needed), '\0');
        std::snprintf(out.data(), out.size() + 1, fmt, std::forward<Args>(args)...);
        return out;
    }
};

} // namespace i18n
