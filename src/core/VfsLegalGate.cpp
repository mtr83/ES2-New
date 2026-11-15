#include "core/VfsLegalGate.hpp"

namespace es2 {

VfsLegalGateResult VfsLegalGate::verify(
    const VolFileSystem& volumes,
    std::span<const RequiredRetailFile> manifest
) {
    VfsLegalGateResult result;
    for (const auto& required : manifest) {
        if (required.relativePath.empty() ||
            required.programMask == 0 ||
            required.minimumSizeBytes == 0) {
            result.error = "The required retail-file manifest contains an invalid entry.";
            result.missingFiles.clear();
            return result;
        }
        if (!volumes.containsFile(
                required.relativePath,
                required.programMask,
                required.minimumSizeBytes)) {
            result.missingFiles.emplace_back(required.relativePath);
        }
    }
    return result;
}

} // namespace es2
