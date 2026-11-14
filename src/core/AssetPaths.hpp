#pragma once

#include <filesystem>
#include <optional>
#include <string>

namespace es2 {

struct AssetPaths {
    std::filesystem::path installRoot;
    std::filesystem::path dataDirectory;
    std::filesystem::path volumeDirectory;
};

struct AssetPathResult {
    std::optional<AssetPaths> paths;
    std::string error;

    explicit operator bool() const noexcept {
        return paths.has_value();
    }
};

AssetPathResult resolveAssetRoot(const std::filesystem::path& selectedPath);

} // namespace es2
