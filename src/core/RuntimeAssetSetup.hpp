#pragma once

#include "core/AssetPaths.hpp"
#include "core/VolFileSystem.hpp"

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace es2 {

struct RuntimeAssetSetupResult {
    std::optional<AssetPaths> assetPaths;
    VolFileSystem volumes;
    std::vector<std::string> candidateFailures;

    explicit operator bool() const noexcept {
        return assetPaths.has_value();
    }
};

RuntimeAssetSetupResult setupRuntimeAssets(
    const std::filesystem::path& selectedPath,
    const std::filesystem::path& savedAssetRoot,
    const std::filesystem::path& executableDirectory
);

} // namespace es2
