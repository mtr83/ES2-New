#include "core/RuntimeAssetSetup.hpp"

#include "core/AssetPaths.hpp"
#include "core/VfsLegalGate.hpp"

#include <algorithm>
#include <array>
#include <filesystem>
#include <string>
#include <utility>
#include <vector>

namespace es2 {
namespace {

constexpr std::array RequiredRuntimeFiles{
    RequiredRetailFile{"DBM/BAY1.DBM", ShellVolumeMask},
    RequiredRetailFile{"DPL/BAY.DPL", ShellVolumeMask},
    RequiredRetailFile{"DBA/MOON.DBA", SimulationVolumeMask},
    RequiredRetailFile{"DPL/WORLD0.DPL", SimulationVolumeMask}
};

using AssetCandidate = std::pair<std::filesystem::path, std::string>;

std::vector<AssetCandidate> buildCandidates(
    const std::filesystem::path& selectedPath,
    const std::filesystem::path& savedAssetRoot,
    const std::filesystem::path& executableDirectory
) {
    std::vector<AssetCandidate> candidates;
    const auto addCandidate = [&candidates](
                                  const std::filesystem::path& path,
                                  std::string source) {
        if (path.empty()) {
            return;
        }
        const auto normalized = path.lexically_normal();
        const auto duplicate = std::find_if(
            candidates.begin(), candidates.end(), [&normalized](const auto& candidate) {
                return candidate.first.lexically_normal() == normalized;
            });
        if (duplicate == candidates.end()) {
            candidates.emplace_back(path, std::move(source));
        }
    };

    if (!selectedPath.empty()) {
        addCandidate(selectedPath, "--data-path");
    } else {
        addCandidate(executableDirectory, "executable directory");
        addCandidate(savedAssetRoot, "saved configuration");
        addCandidate("./orig_data", "./orig_data");
        if (!executableDirectory.empty()) {
            addCandidate(
                executableDirectory / "orig_data", "executable directory/orig_data");
        }
    }
    return candidates;
}

} // namespace

RuntimeAssetSetupResult setupRuntimeAssets(
    const std::filesystem::path& selectedPath,
    const std::filesystem::path& savedAssetRoot,
    const std::filesystem::path& executableDirectory
) {
    RuntimeAssetSetupResult result;
    std::string error;
    for (const auto& [candidate, source] :
         buildCandidates(selectedPath, savedAssetRoot, executableDirectory)) {
        const auto assetPathResult = resolveAssetRoot(candidate);
        if (!assetPathResult) {
            result.candidateFailures.push_back(
                source + " ('" + candidate.string() + "'): " + assetPathResult.error);
            continue;
        }

        VolFileSystem candidateVolumes;
        if (!candidateVolumes.mountDirectory(assetPathResult.paths->volumeDirectory, error)) {
            result.candidateFailures.push_back(
                source + " ('" + candidate.string() + "'): " + error);
            continue;
        }

        const auto legalGate = VfsLegalGate::verify(candidateVolumes, RequiredRuntimeFiles);
        if (!legalGate) {
            std::string failure = legalGate.error;
            for (const auto& missing : legalGate.missingFiles) {
                if (!failure.empty()) {
                    failure += '\n';
                }
                failure += "Missing required VOL member: " + missing;
            }
            result.candidateFailures.push_back(
                source + " ('" + candidate.string() + "'): " + failure);
            continue;
        }

        result.assetPaths = *assetPathResult.paths;
        result.volumes = std::move(candidateVolumes);
        break;
    }
    return result;
}

} // namespace es2
