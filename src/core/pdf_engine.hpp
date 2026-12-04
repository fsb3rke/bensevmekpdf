// Author: fsb3rke
// 04/12/2026

#pragma once

#include <filesystem>
#include <string>
#include <utility>
#include <vector>

namespace pdf {

struct OperationResult {
    bool ok = false;
    std::string error;

    static OperationResult success() { return {true, {}}; }
    static OperationResult failure(std::string msg) { return {false, std::move(msg)}; }
};

struct PermissionInfo {
    bool is_encrypted = false;
    bool user_password_required = false;
    bool allow_print = true;
    bool allow_modify = true;
    bool allow_extract = true;
    bool allow_annotate = true;
    bool allow_assemble = true;
};

struct DocumentMetadata {
    std::vector<std::pair<std::string, std::string>> entries;
};

class Engine {
public:
    static OperationResult get_page_count(const std::filesystem::path& input,
                                          int& out_count,
                                          const std::string& password = "");

    static OperationResult parse_page_ranges(const std::string& range_spec,
                                             int total_pages,
                                             std::vector<int>& out_zero_based_indices);

    static OperationResult merge(const std::vector<std::filesystem::path>& inputs,
                                 const std::filesystem::path& output);

    static OperationResult extract_pages(const std::filesystem::path& input,
                                         const std::filesystem::path& output,
                                         const std::string& range_spec,
                                         const std::string& password = "");

    static OperationResult rotate_pages(const std::filesystem::path& input,
                                        const std::filesystem::path& output,
                                        const std::string& range_spec,
                                        int angle_degrees,
                                        const std::string& password = "");

    static OperationResult inspect_permissions(const std::filesystem::path& input,
                                               PermissionInfo& out_info,
                                               const std::string& password = "");

    static OperationResult strip_restrictions(const std::filesystem::path& input,
                                              const std::filesystem::path& output,
                                              const std::string& password = "");

    static OperationResult read_metadata(const std::filesystem::path& input,
                                         DocumentMetadata& out_meta,
                                         const std::string& password = "");

    static OperationResult write_metadata(const std::filesystem::path& input,
                                          const std::filesystem::path& output,
                                          const DocumentMetadata& meta,
                                          const std::string& password = "");
};

} // namespace pdf
