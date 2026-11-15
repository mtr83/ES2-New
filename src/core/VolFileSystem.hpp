#pragma once

#include "core/VolArchive.hpp"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <iosfwd>
#include <string>
#include <string_view>
#include <vector>
#include <vector>

namespace es2 {

class VolFileSystem {
public:
    bool mountDirectory(const std::filesystem::path& directory, std::string& error);
    std::size_t archiveCount() const noexcept;

    bool listFiles(
        std::string_view directoryPrefix,
        std::uint32_t programMask,
        std::vector<std::string>& output,
        std::string& error
    ) const;
    bool containsFile(
        std::string_view path,
        std::uint32_t programMask,
        std::uint64_t minimumSizeBytes = 1
    ) const;
    bool streamFile(
        std::string_view path,
        std::uint32_t programMask,
        std::ostream& output,
        std::string& error,
        std::uint64_t maximumBytes = VolArchive::DefaultMaximumEntrySize
    ) const;
    bool readFile(
        std::string_view path,
        std::uint32_t programMask,
        std::vector<std::byte>& output,
        std::string& error,
        std::uint64_t maximumBytes = VolArchive::DefaultMaximumEntrySize
    ) const;

private:
    std::vector<VolArchive> archives_;
};

} // namespace es2
