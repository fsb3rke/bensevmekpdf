// Author: fsb3rke
// 04/12/2026

#include "core/pdf_engine.hpp"

#include <qpdf/QPDF.hh>
#include <qpdf/QPDFPageDocumentHelper.hh>
#include <qpdf/QPDFWriter.hh>

#include <exception>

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

} // namespace pdf
