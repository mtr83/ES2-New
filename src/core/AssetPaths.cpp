#include "core/AssetPaths.hpp"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <system_error>
#include <utility>

namespace es2 {
namespace {

std::string lowercase(std::string value) {
    std::transform(value.begin(), value.end(), value.begin(), [](unsigned char ch) {
        return static_cast<char>(std::tolower(ch));
    });
    return value;
}

bool sameName(const std::filesystem::path& path, const char* name) {
    return lowercase(path.filename().string()) == lowercase(name);
}

std::optional<std::filesystem::path> findDirectory(
    const std::filesystem::path& parent,
    const char* name,
    std::string& error
) {
    std::error_code ec;
    std::filesystem::directory_iterator iterator(parent, ec);
    if (ec) {
        error = "Cannot read directory '" + parent.string() + "': " + ec.message();
        return std::nullopt;
    }

    const std::filesystem::directory_iterator end;
    while (iterator != end) {
        const auto& entry = *iterator;
        if (sameName(entry.path(), name)) {
            const bool isDirectory = entry.is_directory(ec);
            if (ec) {
                error = "Cannot inspect '" + entry.path().string() + "': " + ec.message();
                return std::nullopt;
            }
            if (isDirectory) {
                return entry.path();
            }
        }

        iterator.increment(ec);
        if (ec) {
            error = "Cannot read directory '" + parent.string() + "': " + ec.message();
            return std::nullopt;
        }
    }

    return std::nullopt;
}

bool hasVolumeArchive(const std::filesystem::path& directory, std::string& error) {
    std::error_code ec;
    std::filesystem::directory_iterator iterator(directory, ec);
    if (ec) {
        error = "Cannot read volume directory '" + directory.string() + "': " + ec.message();
        return false;
    }

    const std::filesystem::directory_iterator end;
    while (iterator != end) {
        const auto& entry = *iterator;
        if (lowercase(entry.path().extension().string()) == ".vol") {
            const bool isFile = entry.is_regular_file(ec);
            if (ec) {
                error = "Cannot inspect '" + entry.path().string() + "': " + ec.message();
                return false;
            }
            if (isFile) {
                std::ifstream archive(entry.path(), std::ios::binary);
                if (!archive) {
                    error = "Cannot read volume archive '" + entry.path().string() + "'.";
                    return false;
                }
                return true;
            }
        }

        iterator.increment(ec);
        if (ec) {
            error = "Cannot read volume directory '" + directory.string() + "': " + ec.message();
            return false;
        }
    }

    error = "No .VOL archive files were found in '" + directory.string() + "'.";
    return false;
}

} // namespace

AssetPathResult resolveAssetRoot(const std::filesystem::path& selectedPath) {
    if (selectedPath.empty()) {
        return {std::nullopt, "No original game installation path was selected."};
    }

    std::error_code ec;
    const auto selected = std::filesystem::canonical(selectedPath, ec);
    if (ec) {
        return {std::nullopt, "Cannot access '" + selectedPath.string() + "': " + ec.message()};
    }
    const bool isDirectory = std::filesystem::is_directory(selected, ec);
    if (ec) {
        return {std::nullopt, "Cannot inspect '" + selected.string() + "': " + ec.message()};
    }
    if (!isDirectory) {
        return {std::nullopt, "'" + selected.string() + "' is not a directory."};
    }

    std::filesystem::path installRoot;
    std::filesystem::path dataDirectory;
    if (sameName(selected, "DATA")) {
        dataDirectory = selected;
        installRoot = selected.parent_path();
    } else {
        installRoot = selected;
        std::string error;
        auto found = findDirectory(installRoot, "DATA", error);
        if (!found) {
            if (!error.empty()) {
                return {std::nullopt, std::move(error)};
            }
            return {std::nullopt, "Could not locate a DATA directory under '" +
                                      installRoot.string() + "'."};
        }
        dataDirectory = *found;
    }

    std::string error;
    std::filesystem::directory_iterator dataContents(dataDirectory, ec);
    if (ec) {
        return {std::nullopt, "Cannot read DATA directory '" + dataDirectory.string() +
                                  "': " + ec.message()};
    }

    auto volumeDirectory = findDirectory(installRoot, "VOL", error);
    if (!volumeDirectory) {
        if (!error.empty()) {
            return {std::nullopt, std::move(error)};
        }
        return {std::nullopt, "Could not locate a VOL directory beside '" +
                                  dataDirectory.string() + "'."};
    }

    if (!hasVolumeArchive(*volumeDirectory, error)) {
        return {std::nullopt, std::move(error)};
    }

    return {AssetPaths{installRoot, dataDirectory, *volumeDirectory}, {}};
}

} // namespace es2
