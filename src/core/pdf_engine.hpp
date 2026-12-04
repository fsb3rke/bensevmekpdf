// Author: fsb3rke
// 04/12/2026

#pragma once

#include <filesystem>
#include <string>
#include <vector>

namespace pdf {

struct OperationResult {
    bool ok = false;
    std::string error;

    static OperationResult success() { return {true, {}}; }
    static OperationResult failure(std::string msg) { return {false, std::move(msg)}; }
};

class Engine {
public:
    static OperationResult merge(const std::vector<std::filesystem::path>& inputs,
                                 const std::filesystem::path& output);
};

} // namespace pdf
