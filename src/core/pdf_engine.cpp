// Author: fsb3rke
// 04/12/2026

#include "core/pdf_engine.hpp"

#include <qpdf/QPDF.hh>
#include <qpdf/QPDFExc.hh>
#include <qpdf/QPDFObjectHandle.hh>
#include <qpdf/QPDFPageDocumentHelper.hh>
#include <qpdf/QPDFWriter.hh>

#include <algorithm>
#include <array>
#include <exception>

namespace {

constexpr std::array<const char*, 6> kStandardMetaKeys = {
    "Title", "Author", "Subject", "Keywords", "Creator", "Producer"
};

} // namespace

namespace pdf {

OperationResult Engine::merge(const std::vector<std::filesystem::path>& inputs,
                              const std::filesystem::path& output) {
    if (inputs.size() < 2) {
        return OperationResult::failure("Birlestirme icin en az iki PDF dosyasi gerekli.");
    }

    try {
        QPDF target;
        target.emptyPDF();
        QPDFPageDocumentHelper target_doc(target);

        for (const auto& path : inputs) {
            if (!std::filesystem::exists(path)) {
                return OperationResult::failure("Dosya bulunamadi: " + path.filename().string());
            }

            QPDF source;
            source.processFile(path.string().c_str());
            QPDFPageDocumentHelper source_doc(source);

            for (auto& page : source_doc.getAllPages()) {
                target_doc.addPage(page, false);
            }
        }

        QPDFWriter writer(target, output.string().c_str());
        writer.write();
        return OperationResult::success();

    } catch (const std::exception& ex) {
        return OperationResult::failure(ex.what());
    }
}

OperationResult Engine::inspect_permissions(const std::filesystem::path& input,
                                            PermissionInfo& out_info,
                                            const std::string& password) {
    if (!std::filesystem::exists(input)) {
        return OperationResult::failure("Dosya bulunamadi.");
    }

    try {
        QPDF doc;
        doc.processFile(input.string().c_str(), password.empty() ? nullptr : password.c_str());

        out_info = PermissionInfo{};
        out_info.is_encrypted = doc.isEncrypted();
        if (out_info.is_encrypted) {
            out_info.allow_print = doc.allowPrintHighRes() || doc.allowPrintLowRes();
            out_info.allow_modify = doc.allowModifyAll();
            out_info.allow_extract = doc.allowExtractAll();
            out_info.allow_annotate = doc.allowModifyAnnotation();
            out_info.allow_assemble = doc.allowModifyAssembly();
        }
        return OperationResult::success();

    } catch (const QPDFExc& ex) {
        if (ex.getErrorCode() == qpdf_e_password) {
            out_info = PermissionInfo{};
            out_info.is_encrypted = true;
            out_info.user_password_required = true;
            return OperationResult::failure("Dosya acilis sifresi gerektiriyor.");
        }
        return OperationResult::failure(ex.what());
    } catch (const std::exception& ex) {
        return OperationResult::failure(ex.what());
    }
}

OperationResult Engine::strip_restrictions(const std::filesystem::path& input,
                                           const std::filesystem::path& output,
                                           const std::string& password) {
    if (!std::filesystem::exists(input)) {
        return OperationResult::failure("Dosya bulunamadi.");
    }

    try {
        QPDF doc;
        doc.processFile(input.string().c_str(), password.empty() ? nullptr : password.c_str());

        QPDFWriter writer(doc, output.string().c_str());
        writer.setPreserveEncryption(false);
        writer.write();
        return OperationResult::success();

    } catch (const std::exception& ex) {
        return OperationResult::failure(ex.what());
    }
}

OperationResult Engine::read_metadata(const std::filesystem::path& input,
                                      DocumentMetadata& out_meta,
                                      const std::string& password) {
    if (!std::filesystem::exists(input)) {
        return OperationResult::failure("Dosya bulunamadi.");
    }

    try {
        QPDF doc;
        doc.processFile(input.string().c_str(), password.empty() ? nullptr : password.c_str());

        out_meta.entries.clear();
        QPDFObjectHandle trailer = doc.getTrailer();
        QPDFObjectHandle info = trailer.getKey("/Info");

        // Standart alanlari sabit sirayla en uste yerlestir
        for (const char* key : kStandardMetaKeys) {
            std::string pdf_key = std::string("/") + key;
            std::string val;
            if (info.isDictionary() && info.hasKey(pdf_key)) {
                QPDFObjectHandle item = info.getKey(pdf_key);
                if (item.isString()) {
                    val = item.getUTF8Value();
                }
            }
            out_meta.entries.emplace_back(key, std::move(val));
        }

        // Dosyada ozel tanimli baska metadata anahtarlari varsa altina ekle
        if (info.isDictionary()) {
            for (const auto& raw_key : info.getKeys()) {
                std::string clean_key = raw_key.substr(1);
                bool is_standard = std::find(kStandardMetaKeys.begin(), kStandardMetaKeys.end(), clean_key) != kStandardMetaKeys.end();
                if (!is_standard && info.getKey(raw_key).isString()) {
                    out_meta.entries.emplace_back(clean_key, info.getKey(raw_key).getUTF8Value());
                }
            }
        }

        return OperationResult::success();

    } catch (const std::exception& ex) {
        return OperationResult::failure(ex.what());
    }
}

OperationResult Engine::write_metadata(const std::filesystem::path& input,
                                       const std::filesystem::path& output,
                                       const DocumentMetadata& meta,
                                       const std::string& password) {
    if (!std::filesystem::exists(input)) {
        return OperationResult::failure("Dosya bulunamadi.");
    }

    try {
        QPDF doc;
        doc.processFile(input.string().c_str(), password.empty() ? nullptr : password.c_str());

        QPDFObjectHandle trailer = doc.getTrailer();
        QPDFObjectHandle info = trailer.getKey("/Info");
        if (!info.isDictionary()) {
            info = doc.makeIndirectObject(QPDFObjectHandle::newDictionary());
            trailer.replaceKey("/Info", info);
        }

        for (const auto& [key, val] : meta.entries) {
            if (key.empty()) {
                continue;
            }
            std::string pdf_key = "/" + key;
            if (val.empty()) {
                info.removeKey(pdf_key);
            } else {
                info.replaceKey(pdf_key, QPDFObjectHandle::newUnicodeString(val));
            }
        }

        QPDFWriter writer(doc, output.string().c_str());
        writer.write();
        return OperationResult::success();

    } catch (const std::exception& ex) {
        return OperationResult::failure(ex.what());
    }
}

} // namespace pdf
