// Author: fsb3rke
// 04/12/2026

#include "core/pdf_engine.hpp"

#include <qpdf/QPDF.hh>
#include <qpdf/QPDFObjectHandle.hh>
#include <qpdf/QPDFPageDocumentHelper.hh>
#include <qpdf/QPDFPageObjectHelper.hh>
#include <qpdf/QPDFWriter.hh>
#include <qpdf/QUtil.hh>

#include <algorithm>
#include <cctype>
#include <exception>
#include <memory>
#include <set>
#include <sstream>
#include <string>
#include <vector>

namespace fs = std::filesystem;

namespace {

std::string to_utf8_path(const fs::path& p) {
    return p.u8string();
}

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

bool parse_page_ranges(const std::string& spec, int total_pages, std::vector<int>& out_indices, std::string& err) {
    out_indices.clear();
    if (total_pages <= 0) {
        err = "PDF belgesinde geçerli sayfa bulunamadı.";
        return false;
    }

    const std::string cleaned = trim(spec);
    if (cleaned.empty()) {
        out_indices.reserve(static_cast<size_t>(total_pages));
        for (int i = 0; i < total_pages; ++i) {
            out_indices.push_back(i);
        }
        return true;
    }

    std::set<int> unique_pages;
    std::stringstream ss(cleaned);
    std::string token;

    while (std::getline(ss, token, ',')) {
        token = trim(token);
        if (token.empty()) continue;

        const size_t dash = token.find('-');
        try {
            if (dash == std::string::npos) {
                int page_num = std::stoi(token);
                if (page_num < 1 || page_num > total_pages) {
                    err = "Sayfa aralığı belge sınırlarının dışında (1-" + std::to_string(total_pages) + ").";
                    return false;
                }
                unique_pages.insert(page_num - 1);
            } else {
                const std::string lhs = trim(token.substr(0, dash));
                const std::string rhs = trim(token.substr(dash + 1));
                if (lhs.empty() || rhs.empty()) {
                    err = "Geçersiz sayfa aralığı biçimi: " + token;
                    return false;
                }
                int start_page = std::stoi(lhs);
                int end_page = std::stoi(rhs);
                if (start_page > end_page || start_page < 1 || end_page > total_pages) {
                    err = "Geçersiz sayfa aralığı (" + token + "). Geçerli aralık: 1-" + std::to_string(total_pages);
                    return false;
                }
                for (int p = start_page; p <= end_page; ++p) {
                    unique_pages.insert(p - 1);
                }
            }
        } catch (const std::exception&) {
            err = "Sayfa aralığı çözümlenemedi: " + token;
            return false;
        }
    }

    if (unique_pages.empty()) {
        err = "İşlenecek geçerli sayfa seçilmedi.";
        return false;
    }

    out_indices.assign(unique_pages.begin(), unique_pages.end());
    return true;
}

bool validate_input_file(const fs::path& input_path, std::string& err) {
    std::error_code ec;
    if (input_path.empty() || !fs::exists(input_path, ec) || !fs::is_regular_file(input_path, ec)) {
        err = "Girdi dosyası bulunamadı: " + to_utf8_path(input_path);
        return false;
    }
    return true;
}

bool validate_output_parent(const fs::path& output_path, std::string& err) {
    if (output_path.empty()) {
        err = "Çıktı dosya yolu belirtilmedi.";
        return false;
    }
    const fs::path parent = output_path.parent_path();
    if (!parent.empty()) {
        std::error_code ec;
        if (!fs::exists(parent, ec) || !fs::is_directory(parent, ec)) {
            err = "Hedef klasör bulunamadı: " + to_utf8_path(parent);
            return false;
        }
    }
    return true;
}

} // namespace

namespace pdf {

OperationResult Engine::merge(const std::vector<fs::path>& inputs, const fs::path& output_path) {
    if (inputs.size() < 2) {
        return {false, "Birleştirme için en az 2 PDF dosyası gereklidir."};
    }

    std::string err;
    if (!validate_output_parent(output_path, err)) {
        return {false, err};
    }

    for (const auto& in_path : inputs) {
        if (!validate_input_file(in_path, err)) {
            return {false, err};
        }
    }

    try {
        QPDF out_pdf;
        out_pdf.emptyPDF();
        QPDFPageDocumentHelper out_dh(out_pdf);

        std::vector<std::unique_ptr<QPDF>> source_docs;
        source_docs.reserve(inputs.size());

        for (const auto& in_path : inputs) {
            auto src = std::make_unique<QPDF>();
            const std::string in_utf8 = to_utf8_path(in_path);
            src->processFile(in_utf8.c_str());

            QPDFPageDocumentHelper src_dh(*src);
            for (auto& page : src_dh.getAllPages()) {
                out_dh.addPage(page, false);
            }
            source_docs.push_back(std::move(src));
        }

        const std::string out_utf8 = to_utf8_path(output_path);
        QPDFWriter writer(out_pdf, out_utf8.c_str());
        writer.setObjectStreamMode(qpdf_o_generate);
        writer.write();

        return {true, {}};
    } catch (const std::exception& ex) {
        return {false, ex.what()};
    }
}

OperationResult Engine::extract_pages(const fs::path& input_path,
                                      const fs::path& output_path,
                                      const std::string& range_spec,
                                      const std::string& password) {
    std::string err;
    if (!validate_input_file(input_path, err) || !validate_output_parent(output_path, err)) {
        return {false, err};
    }

    try {
        QPDF in_pdf;
        const std::string in_utf8 = to_utf8_path(input_path);
        in_pdf.processFile(in_utf8.c_str(), password.empty() ? nullptr : password.c_str());

        QPDFPageDocumentHelper in_dh(in_pdf);
        auto all_pages = in_dh.getAllPages();

        std::vector<int> selected_indices;
        if (!::parse_page_ranges(range_spec, static_cast<int>(all_pages.size()), selected_indices, err)) {
            return {false, err};
        }

        QPDF out_pdf;
        out_pdf.emptyPDF();
        QPDFPageDocumentHelper out_dh(out_pdf);

        for (int idx : selected_indices) {
            out_dh.addPage(all_pages[static_cast<size_t>(idx)], false);
        }

        const std::string out_utf8 = to_utf8_path(output_path);
        QPDFWriter writer(out_pdf, out_utf8.c_str());
        writer.setObjectStreamMode(qpdf_o_generate);
        writer.write();

        return {true, {}};
    } catch (const std::exception& ex) {
        return {false, ex.what()};
    }
}

OperationResult Engine::rotate_pages(const fs::path& input_path,
                                     const fs::path& output_path,
                                     const std::string& range_spec,
                                     int angle_degrees,
                                     const std::string& password) {
    std::string err;
    if (!validate_input_file(input_path, err) || !validate_output_parent(output_path, err)) {
        return {false, err};
    }

    try {
        QPDF pdf;
        const std::string in_utf8 = to_utf8_path(input_path);
        pdf.processFile(in_utf8.c_str(), password.empty() ? nullptr : password.c_str());

        QPDFPageDocumentHelper dh(pdf);
        auto all_pages = dh.getAllPages();

        std::vector<int> selected_indices;
        if (!::parse_page_ranges(range_spec, static_cast<int>(all_pages.size()), selected_indices, err)) {
            return {false, err};
        }

        for (int idx : selected_indices) {
            all_pages[static_cast<size_t>(idx)].rotatePage(angle_degrees, true);
        }

        const std::string out_utf8 = to_utf8_path(output_path);
        QPDFWriter writer(pdf, out_utf8.c_str());
        writer.setPreserveEncryption(false);
        writer.write();

        return {true, {}};
    } catch (const std::exception& ex) {
        return {false, ex.what()};
    }
}

OperationResult Engine::get_page_count(const fs::path& input_path,
                                       int& out_page_count,
                                       const std::string& password) {
    out_page_count = 0;
    std::string err;
    if (!validate_input_file(input_path, err)) {
        return {false, err};
    }

    try {
        QPDF pdf;
        const std::string in_utf8 = to_utf8_path(input_path);
        pdf.processFile(in_utf8.c_str(), password.empty() ? nullptr : password.c_str());

        QPDFPageDocumentHelper dh(pdf);
        out_page_count = static_cast<int>(dh.getAllPages().size());
        return {true, {}};
    } catch (const std::exception& ex) {
        return {false, ex.what()};
    }
}

OperationResult Engine::inspect_permissions(const fs::path& input_path,
                                            PermissionInfo& out_info,
                                            const std::string& password) {
    out_info = PermissionInfo{};
    std::string err;
    if (!validate_input_file(input_path, err)) {
        return {false, err};
    }

    try {
        QPDF pdf;
        const std::string in_utf8 = to_utf8_path(input_path);
        pdf.processFile(in_utf8.c_str(), password.empty() ? nullptr : password.c_str());

        out_info.is_encrypted = pdf.isEncrypted();
        if (!out_info.is_encrypted) {
            out_info.allow_print = true;
            out_info.allow_modify = true;
            out_info.allow_annotate = true;
            out_info.allow_extract = true;
            out_info.allow_assemble = true;
        } else {
            out_info.allow_print = pdf.allowPrintHighRes() || pdf.allowPrintLowRes();
            out_info.allow_modify = pdf.allowModifyAll();
            out_info.allow_annotate = pdf.allowModifyAnnotation();
            out_info.allow_extract = pdf.allowExtractAll();
            out_info.allow_assemble = pdf.allowModifyAssembly();
        }
        return {true, {}};
    } catch (const std::exception& ex) {
        return {false, ex.what()};
    }
}

OperationResult Engine::strip_restrictions(const fs::path& input_path,
                                           const fs::path& output_path,
                                           const std::string& password) {
    std::string err;
    if (!validate_input_file(input_path, err) || !validate_output_parent(output_path, err)) {
        return {false, err};
    }

    try {
        QPDF pdf;
        const std::string in_utf8 = to_utf8_path(input_path);
        pdf.processFile(in_utf8.c_str(), password.empty() ? nullptr : password.c_str());

        const std::string out_utf8 = to_utf8_path(output_path);
        QPDFWriter writer(pdf, out_utf8.c_str());
        writer.setPreserveEncryption(false);
        writer.write();

        return {true, {}};
    } catch (const std::exception& ex) {
        return {false, ex.what()};
    }
}

OperationResult Engine::read_metadata(const fs::path& input_path,
                                      DocumentMetadata& out_meta,
                                      const std::string& password) {
    out_meta.entries.clear();
    std::string err;
    if (!validate_input_file(input_path, err)) {
        return {false, err};
    }

    try {
        QPDF pdf;
        const std::string in_utf8 = to_utf8_path(input_path);
        pdf.processFile(in_utf8.c_str(), password.empty() ? nullptr : password.c_str());

        QPDFObjectHandle trailer = pdf.getTrailer();
        QPDFObjectHandle info = trailer.getKey("/Info");

        const std::vector<std::string> standard_keys = {
            "Title", "Author", "Subject", "Keywords", "Creator", "Producer"
        };

        std::set<std::string> seen;
        for (const auto& k : standard_keys) {
            std::string val;
            if (info.isDictionary() && info.hasKey("/" + k)) {
                QPDFObjectHandle item = info.getKey("/" + k);
                if (item.isString()) {
                    val = item.getUTF8Value();
                }
            }
            out_meta.entries.emplace_back(k, val);
            seen.insert(k);
        }

        if (info.isDictionary()) {
            for (const auto& raw_key : info.getKeys()) {
                std::string clean_key = (!raw_key.empty() && raw_key[0] == '/') ? raw_key.substr(1) : raw_key;
                if (seen.count(clean_key)) continue;

                QPDFObjectHandle item = info.getKey(raw_key);
                if (item.isString()) {
                    out_meta.entries.emplace_back(clean_key, item.getUTF8Value());
                }
            }
        }

        return {true, {}};
    } catch (const std::exception& ex) {
        return {false, ex.what()};
    }
}

OperationResult Engine::write_metadata(const fs::path& input_path,
                                       const fs::path& output_path,
                                       const DocumentMetadata& meta,
                                       const std::string& password) {
    std::string err;
    if (!validate_input_file(input_path, err) || !validate_output_parent(output_path, err)) {
        return {false, err};
    }

    try {
        QPDF pdf;
        const std::string in_utf8 = to_utf8_path(input_path);
        pdf.processFile(in_utf8.c_str(), password.empty() ? nullptr : password.c_str());

        QPDFObjectHandle info = QPDFObjectHandle::newDictionary();
        for (const auto& [k, v] : meta.entries) {
            const std::string key_name = trim(k);
            if (key_name.empty()) continue;
            const std::string pdf_key = (key_name[0] == '/') ? key_name : ("/" + key_name);
            info.replaceKey(pdf_key, QPDFObjectHandle::newUnicodeString(v));
        }

        pdf.getTrailer().replaceKey("/Info", pdf.makeIndirectObject(info));

        const std::string out_utf8 = to_utf8_path(output_path);
        QPDFWriter writer(pdf, out_utf8.c_str());
        writer.setPreserveEncryption(false);
        writer.write();

        return {true, {}};
    } catch (const std::exception& ex) {
        return {false, ex.what()};
    }
}

} // namespace pdf
