#pragma once

#include "core/VolFileSystem.hpp"

#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace es2 {

struct RequiredRetailFile {
    std::string_view relativePath;
    std::uint32_t programMask;
    std::uint64_t minimumSizeBytes = 1;
};

struct VfsLegalGateResult {
    std::vector<std::string> missingFiles;
    std::string error;

    explicit operator bool() const noexcept {
        return error.empty() && missingFiles.empty();
    }
};

class VfsLegalGate {
public:
    [[nodiscard]] static VfsLegalGateResult verify(
        const VolFileSystem& volumes,
        std::span<const RequiredRetailFile> manifest
    );
};

} // namespace es2
