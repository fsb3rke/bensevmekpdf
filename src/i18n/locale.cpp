// Author: fsb3rke
// 04/12/2026

#include "i18n/locale.hpp"

#include <array>

namespace {

using i18n::Key;
using i18n::Lang;

constexpr size_t kLangCount = static_cast<size_t>(Lang::Count);
constexpr size_t kKeyCount = static_cast<size_t>(Key::Count);

struct Entry {
    Key key;
    const char* tr;
    const char* en;
};

constexpr std::array<Entry, kKeyCount> kTable = {{
    // Tabs
    {Key::TabMerge,             "PDF Birleştir",                                       "Merge PDF"},
    {Key::TabPageOps,           "Böl & Döndür",                                        "Split & Rotate"},
    {Key::TabPermissions,       "İzinler & Kilit Aç",                                  "Permissions & Unlock"},
    {Key::TabMetadata,          "Metadata Düzenle",                                    "Edit Metadata"},

    // Common & Dialogs
    {Key::PasswordOptional,     "Şifre (Varsa)",                                       "Password (Optional)"},
    {Key::BtnClear,             "Temizle",                                             "Clear"},
    {Key::BtnSaveChanges,       "Değişiklikleri Kaydet...",                            "Save Changes..."},
    {Key::BtnSelectFile,        "PDF Seç...",                                          "Select PDF..."},
    {Key::BtnAddFiles,          "PDF Ekle...",                                         "Add PDFs..."},
    {Key::DialogOpenPdfTitle,   "PDF Dosyası Seç",                                     "Select PDF File"},
    {Key::DialogSavePdfTitle,   "PDF Olarak Kaydet",                                   "Save PDF As"},
    {Key::StatusReady,          "PDF dosyalarını sürükleyin veya Cmd/Ctrl+O ile seçin.", "Drag and drop PDF files or press Cmd/Ctrl+O."},
    {Key::StatusProcessing,     "PDF işleniyor, lütfen bekleyin...",                   "Processing PDF, please wait..."},
    {Key::StatusNoValidPdf,     "Geçerli bir .pdf dosyası bulunamadı.",                "No valid .pdf file found."},
    {Key::StatusCanceled,       "İşlem iptal edildi.",                                 "Operation canceled."},
    {Key::DropOverlayHint,      "PDF Dosyalarını Buraya Bırakın",                      "Drop PDF Files Here"},

    // Merge
    {Key::MergeEmptyHint,       "Birleştirilecek .pdf dosyalarını sürükleyin veya 'PDF Ekle...' butonunu kullanın.", "Drop .pdf files here or click 'Add PDFs...'."},
    {Key::MergeAction,          "Birleştir ve Kaydet...",                              "Merge & Save..."},
    {Key::MergeAddedFmt,        "%zu dosya birleştirme listesine eklendi.",            "Added %zu file(s) to the merge queue."},
    {Key::MergeSavedFmt,        "Kaydedildi: %s",                                      "Saved: %s"},

    // Page Ops
    {Key::PageOpsEmptyHint,     "Sayfalarını bölmek veya döndürmek için bir PDF sürükleyin ya da seçin.", "Drop or select a PDF file to split or rotate pages."},
    {Key::PageOpsSelectedFmt,   "Seçili Dosya: %s (%d sayfa)",                         "Selected File: %s (%d pages)"},
    {Key::PageOpsRangeLabel,    "Sayfa Aralığı",                                       "Page Range"},
    {Key::PageOpsRangeHint,     "Örn: 1-3, 5 (Boş = Tüm sayfalar)",                    "e.g. 1-3, 5 (Empty = All pages)"},
    {Key::PageOpsRefreshCount,  "Sayfa Sayısını Yenile",                               "Refresh Page Count"},
    {Key::PageOpsSplitHeader,   "1. Sayfaları Ayıkla (Split)",                         "1. Extract Pages (Split)"},
    {Key::PageOpsSplitDesc,     "Belirtilen sayfa aralığını yeni bir PDF dosyası olarak dışarı aktarır.", "Exports the specified page range as a new PDF document."},
    {Key::PageOpsSplitBtn,      "Seçili Sayfaları Ayıkla ve Kaydet...",                "Extract & Save Pages..."},
    {Key::PageOpsSplitSavedFmt, "Ayıklanan sayfalar kaydedildi: %s",                   "Extracted pages saved: %s"},
    {Key::PageOpsRotateHeader,  "2. Sayfaları Döndür (Rotate)",                        "2. Rotate Pages"},
    {Key::PageOpsRotateDesc,    "Belirtilen sayfaları (boş bırakılırsa tüm belgeyi) döndürür.", "Rotates specified pages (or entire document if empty)."},
    {Key::PageOpsRotateAngle,   "Döndürme Açısı",                                      "Rotation Angle"},
    {Key::PageOpsRotateBtn,     "Döndür ve Kaydet...",                                 "Rotate & Save..."},
    {Key::PageOpsRotateSavedFmt,"Döndürülmüş PDF kaydedildi: %s",                      "Rotated PDF saved: %s"},
    {Key::Rot90Cw,              "90 Derece Sağa (Saat Yönü)",                          "90° Clockwise"},
    {Key::Rot90Ccw,             "90 Derece Sola (Saat Yönü Tersi)",                    "90° Counter-Clockwise"},
    {Key::Rot180,               "180 Derece (Ters Çevir)",                             "180° (Flip)"},

    // Permissions
    {Key::PermEmptyHint,        "İzinlerini incelemek veya kilidini açmak için bir PDF sürükleyin ya da seçin.", "Drop or select a PDF file to inspect permissions or unlock."},
    {Key::PermSelectedFmt,      "Seçili Dosya: %s",                                    "Selected File: %s"},
    {Key::PermRescan,           "Yeniden Tara",                                        "Rescan"},
    {Key::PermColRule,          "Yetki / Durum",                                       "Permission / Status"},
    {Key::PermColAccess,        "Erişim",                                              "Access"},
    {Key::PermAllowed,          "İzin Veriliyor",                                      "Allowed"},
    {Key::PermRestricted,       "Kısıtlı",                                             "Restricted"},
    {Key::PermActive,           "Aktif",                                               "Active"},
    {Key::PermNone,             "Koruma Yok",                                          "Unprotected"},
    {Key::PermRowEncryption,    "Şifreleme / Kilit Koruma",                            "Encryption / Lock Protection"},
    {Key::PermRowPrint,         "Yazdırma (Print)",                                    "Printing"},
    {Key::PermRowModify,        "İçerik Düzenleme (Modify)",                           "Content Modification"},
    {Key::PermRowAnnotate,      "Üstüne Çizim / Yorum / Form (Annotate)",              "Annotations / Drawing / Forms"},
    {Key::PermRowExtract,       "Metin ve Görsel Kopyalama (Extract)",                 "Content Extraction / Copy"},
    {Key::PermRowAssemble,      "Sayfa Ekleme / Silme / Döndürme",                     "Page Assembly / Rotate / Delete"},
    {Key::PermUnlockBtn,        "Tüm Kısıtlamaları Kaldır ve Kaydet...",               "Remove All Restrictions & Save..."},
    {Key::PermUnlockedFmt,      "Kısıtlamalar kaldırıldı: %s",                         "Restrictions removed: %s"},
    {Key::PermLoadedFmt,        "İzinler okundu: %s",                                  "Permissions inspected: %s"},

    // Metadata
    {Key::MetaEmptyHint,        "Metadata bilgilerini görmek ve düzenlemek için bir PDF sürükleyin ya da seçin.", "Drop or select a PDF file to view and edit metadata."},
    {Key::MetaSelectedFmt,      "Seçili Dosya: %s",                                    "Selected File: %s"},
    {Key::MetaColKey,           "Alan (Key)",                                          "Field (Key)"},
    {Key::MetaColValue,         "Değer (Value)",                                       "Value"},
    {Key::MetaNewKeyHint,       "Yeni alan adı...",                                    "New field name..."},
    {Key::MetaAddFieldBtn,      "Alan Ekle",                                           "Add Field"},
    {Key::MetaSavedFmt,         "Metadata kaydedildi: %s",                             "Metadata saved: %s"},
    {Key::MetaLoadedFmt,        "Metadata yüklendi: %s",                               "Metadata loaded: %s"},
}};

static_assert([]() constexpr {
    for (size_t i = 0; i < kKeyCount; ++i) {
        if (static_cast<size_t>(kTable[i].key) != i) return false;
    }
    return true;
}(), "kTable sirasi i18n::Key enum sirasiyla birebir eslesmelidir.");

Lang g_current_lang = Lang::Tr;

} // namespace

namespace i18n {

void Strings::set_language(Lang lang) {
    if (static_cast<size_t>(lang) < kLangCount) {
        g_current_lang = lang;
    }
}

Lang Strings::current_language() {
    return g_current_lang;
}

const char* Strings::get(Key key) {
    const auto idx = static_cast<size_t>(key);
    if (idx >= kKeyCount) {
        return "";
    }
    return (g_current_lang == Lang::Tr) ? kTable[idx].tr : kTable[idx].en;
}

} // namespace i18n
