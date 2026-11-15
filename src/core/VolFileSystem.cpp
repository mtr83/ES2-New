#include "core/VolFileSystem.hpp"

#include <algorithm>
#include <system_error>
#include <unordered_map>
#include <utility>

namespace es2 {
namespace {

std::string lowercase(std::string value) {
    std::transform(value.begin(), value.end(), value.begin(), [](unsigned char ch) {
        if (ch >= 'A' && ch <= 'Z') {
            return static_cast<char>(ch - 'A' + 'a');
        }
        return static_cast<char>(ch);
    });
    return value;
}

std::string lookupPath(std::string_view path) {
    std::string key;
    key.reserve(path.size());
    for (const auto character : path) {
        const auto ch = static_cast<unsigned char>(character);
        if (ch == '\\') {
            key.push_back('/');
        } else if (ch >= 'A' && ch <= 'Z') {
            key.push_back(static_cast<char>(ch - 'A' + 'a'));
        } else {
            key.push_back(static_cast<char>(ch));
        }
    }
    return key;
}

} // namespace

bool VolFileSystem::mountDirectory(
    const std::filesystem::path& directory,
    std::string& error
) {
    std::error_code ec;
    const bool isDirectory = std::filesystem::is_directory(directory, ec);
    if (ec) {
        error = "Cannot inspect VOL directory '" + directory.string() + "': " + ec.message();
        return false;
    }
    if (!isDirectory) {
        error = "'" + directory.string() + "' is not a directory.";
        return false;
    }

    std::vector<std::filesystem::path> paths;
    std::filesystem::directory_iterator iterator(directory, ec);
    if (ec) {
        error = "Cannot read VOL directory '" + directory.string() + "': " + ec.message();
        return false;
    }
    const std::filesystem::directory_iterator end;
    while (iterator != end) {
        const auto& entry = *iterator;
        if (lowercase(entry.path().extension().string()) == ".vol") {
            const bool regularFile = entry.is_regular_file(ec);
            if (ec) {
                error = "Cannot inspect '" + entry.path().string() + "': " + ec.message();
                return false;
            }
            if (regularFile) {
                paths.push_back(entry.path());
            }
        }

        iterator.increment(ec);
        if (ec) {
            error = "Cannot read VOL directory '" + directory.string() + "': " + ec.message();
            return false;
        }
    }
    if (paths.empty()) {
        error = "No .VOL archive files were found in '" + directory.string() + "'.";
        return false;
    }

    std::sort(paths.begin(), paths.end(), [](const auto& left, const auto& right) {
        return lowercase(left.filename().string()) < lowercase(right.filename().string());
    });

    std::vector<VolArchive> mounted;
    mounted.reserve(paths.size());
    for (const auto& path : paths) {
        auto result = VolArchive::open(path);
        if (!result) {
            error = "Cannot mount '" + path.filename().string() + "': " + result.error;
            return false;
        }
        mounted.push_back(std::move(*result.archive));
    }
    std::stable_sort(mounted.begin(), mounted.end(), [](const auto& left, const auto& right) {
        return left.precedence() > right.precedence();
    });

    archives_ = std::move(mounted);
    error.clear();
    return true;
}

std::size_t VolFileSystem::archiveCount() const noexcept {
    return archives_.size();
}

bool VolFileSystem::containsFile(
    std::string_view path,
    std::uint32_t programMask,
    std::uint64_t minimumSizeBytes
) const {
    if (programMask == 0) {
        return false;
    }
    for (const auto& archive : archives_) {
        if ((archive.programMask() & programMask) == 0) {
            continue;
        }
        const auto* entry = archive.find(path);
        if (entry != nullptr && entry->contentSize >= minimumSizeBytes) {
            return true;
        }
    }
    return false;
}

bool VolFileSystem::listFiles(
    std::string_view directoryPrefix,
    std::uint32_t programMask,
    std::vector<std::string>& output,
    std::string& error
) const {
    if (programMask == 0) {
        error = "A non-zero program mask is required for VOL lookup.";
        return false;
    }

    auto prefix = lookupPath(directoryPrefix);
    if (!prefix.empty() && prefix.back() != '/') {
        prefix.push_back('/');
    }

    std::unordered_map<std::string, std::string> uniqueEntries;
    for (const auto& archive : archives_) {
        if ((archive.programMask() & programMask) == 0) {
            continue;
        }
        for (const auto& entry : archive.entries()) {
            const auto key = lookupPath(entry.path);
            if (key.starts_with(prefix)) {
                uniqueEntries.try_emplace(key, entry.path);
            }
        }
    }

    std::vector<std::string> listed;
    listed.reserve(uniqueEntries.size());
    for (auto& [key, path] : uniqueEntries) {
        (void)key;
        listed.push_back(std::move(path));
    }
    std::sort(listed.begin(), listed.end(), [](const auto& left, const auto& right) {
        return lookupPath(left) < lookupPath(right);
    });

    output = std::move(listed);
    error.clear();
    return true;
}

bool VolFileSystem::streamFile(
    std::string_view path,
    std::uint32_t programMask,
    std::ostream& output,
    std::string& error,
    std::uint64_t maximumBytes
) const {
    if (programMask == 0) {
        error = "A non-zero program mask is required for VOL lookup.";
        return false;
    }
    for (const auto& archive : archives_) {
        if ((archive.programMask() & programMask) != 0 && archive.find(path) != nullptr) {
            return archive.streamEntry(path, output, error, maximumBytes);
        }
    }
    error = "No mounted VOL archive for program mask " + std::to_string(programMask) +
            " contains entry '" + std::string(path) + "'.";
    return false;
}

bool VolFileSystem::readFile(
    std::string_view path,
    std::uint32_t programMask,
    std::vector<std::byte>& output,
    std::string& error,
    std::uint64_t maximumBytes
) const {
    if (programMask == 0) {
        error = "A non-zero program mask is required for VOL lookup.";
        return false;
    }
    for (const auto& archive : archives_) {
        if ((archive.programMask() & programMask) != 0 && archive.find(path) != nullptr) {
            return archive.readEntry(path, output, error, maximumBytes);
        }
    }
    error = "No mounted VOL archive for program mask " + std::to_string(programMask) +
            " contains entry '" + std::string(path) + "'.";
    return false;
}

} // namespace es2
