// Author: fsb3rke
// 04/12/2026

#include "core/pdf_engine.hpp"

#include <qpdf/QPDF.hh>
#include <qpdf/QPDFExc.hh>
#include <qpdf/QPDFObjectHandle.hh>
#include <qpdf/QPDFPageDocumentHelper.hh>
#include <qpdf/QPDFPageObjectHelper.hh>
#include <qpdf/QPDFWriter.hh>

#include <algorithm>
#include <array>
#include <cctype>
#include <exception>
#include <numeric>
#include <sstream>

namespace {

constexpr std::array<const char*, 6> kStandardMetaKeys = {
    "Title", "Author", "Subject", "Keywords", "Creator", "Producer"
};

std::string trim(const std::string& s) {
    size_t start = 0;
    while (start < s.size() && std::isspace(static_cast<unsigned char>(s[start]))) {
        ++start;
    }
    size_t end = s.size();
    while (end > start && std::isspace(static_cast<unsigned char>(s[end - 1]))) {
        --end;
    }
    return s.substr(start, end - start);
}

bool parse_positive_int(const std::string& s, int& out_val) {
    if (s.empty()) return false;
    for (unsigned char c : s) {
        if (!std::isdigit(c)) return false;
    }
    try {
        out_val = std::stoi(s);
        return out_val > 0;
    } catch (...) {
        return false;
    }
}

} // namespace

namespace pdf {

OperationResult Engine::get_page_count(const std::filesystem::path& input,
                                       int& out_count,
                                       const std::string& password) {
    if (!std::filesystem::exists(input)) {
        return OperationResult::failure("Dosya bulunamadi.");
    }

    try {
        QPDF doc;
        doc.processFile(input.string().c_str(), password.empty() ? nullptr : password.c_str());
        QPDFPageDocumentHelper page_doc(doc);
        out_count = static_cast<int>(page_doc.getAllPages().size());
        return OperationResult::success();
    } catch (const std::exception& ex) {
        return OperationResult::failure(ex.what());
    }
}

OperationResult Engine::parse_page_ranges(const std::string& range_spec,
                                          int total_pages,
                                          std::vector<int>& out_zero_based_indices) {
    out_zero_based_indices.clear();
    if (total_pages <= 0) {
        return OperationResult::failure("PDF icinde gecerli sayfa bulunamadi.");
    }

    const std::string cleaned = trim(range_spec);
    if (cleaned.empty()) {
        out_zero_based_indices.resize(static_cast<size_t>(total_pages));
        std::iota(out_zero_based_indices.begin(), out_zero_based_indices.end(), 0);
        return OperationResult::success();
    }

    std::stringstream ss(cleaned);
    std::string token;
    while (std::getline(ss, token, ',')) {
        token = trim(token);
        if (token.empty()) {
            return OperationResult::failure("Gecersiz virgul kullanimi.");
        }

        const size_t dash_pos = token.find('-');
        if (dash_pos == std::string::npos) {
            int page_num = 0;
            if (!parse_positive_int(token, page_num)) {
                return OperationResult::failure("Gecersiz sayfa numarasi: " + token);
            }
            if (page_num > total_pages) {
                return OperationResult::failure("Sayfa sinir disinda (" + token + " / " + std::to_string(total_pages) + ").");
            }
            out_zero_based_indices.push_back(page_num - 1);
        } else {
            const std::string left = trim(token.substr(0, dash_pos));
            const std::string right = trim(token.substr(dash_pos + 1));

            int start_page = 0;
            int end_page = 0;
            if (!parse_positive_int(left, start_page) || !parse_positive_int(right, end_page)) {
                return OperationResult::failure("Gecersiz sayfa araligi: " + token);
            }
            if (start_page > end_page) {
                return OperationResult::failure("Baslangic sayfasi bitisten buyuk olamaz: " + token);
            }
            if (end_page > total_pages) {
                return OperationResult::failure("Aralik toplam sayfa sayisini asiyor: " + token);
            }

            for (int p = start_page; p <= end_page; ++p) {
                out_zero_based_indices.push_back(p - 1);
            }
        }
    }

    if (out_zero_based_indices.empty()) {
        return OperationResult::failure("Secili sayfa bulunamadi.");
    }

    return OperationResult::success();
}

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

OperationResult Engine::extract_pages(const std::filesystem::path& input,
                                      const std::filesystem::path& output,
                                      const std::string& range_spec,
                                      const std::string& password) {
    if (!std::filesystem::exists(input)) {
        return OperationResult::failure("Dosya bulunamadi.");
    }

    try {
        QPDF source;
        source.processFile(input.string().c_str(), password.empty() ? nullptr : password.c_str());
        QPDFPageDocumentHelper source_doc(source);
        auto pages = source_doc.getAllPages();

        std::vector<int> indices;
        const auto parse_res = parse_page_ranges(range_spec, static_cast<int>(pages.size()), indices);
        if (!parse_res.ok) {
            return parse_res;
        }

        QPDF target;
        target.emptyPDF();
        QPDFPageDocumentHelper target_doc(target);

        for (int idx : indices) {
            target_doc.addPage(pages[static_cast<size_t>(idx)], false);
        }

        QPDFWriter writer(target, output.string().c_str());
        writer.write();
        return OperationResult::success();

    } catch (const std::exception& ex) {
        return OperationResult::failure(ex.what());
    }
}

OperationResult Engine::rotate_pages(const std::filesystem::path& input,
                                     const std::filesystem::path& output,
                                     const std::string& range_spec,
                                     int angle_degrees,
                                     const std::string& password) {
    if (!std::filesystem::exists(input)) {
        return OperationResult::failure("Dosya bulunamadi.");
    }
    if (angle_degrees % 90 != 0) {
        return OperationResult::failure("Dondurme acisi 90 derecenin kati olmalidir.");
    }

    try {
        QPDF doc;
        doc.processFile(input.string().c_str(), password.empty() ? nullptr : password.c_str());
        QPDFPageDocumentHelper page_doc(doc);
        auto pages = page_doc.getAllPages();

        std::vector<int> indices;
        const auto parse_res = parse_page_ranges(range_spec, static_cast<int>(pages.size()), indices);
        if (!parse_res.ok) {
            return parse_res;
        }

        for (int idx : indices) {
            pages[static_cast<size_t>(idx)].rotatePage(angle_degrees, true);
        }

        QPDFWriter writer(doc, output.string().c_str());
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
