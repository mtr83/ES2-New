#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <iosfwd>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace es2 {

inline constexpr std::uint32_t SimulationVolumeMask = 0x00000001;
inline constexpr std::uint32_t ShellVolumeMask = 0x00000100;

struct VolEntry {
    std::string path;
    std::uint8_t directoryIndex = 0;
    std::uint8_t compressionType = 0;
    std::uint32_t contentSize = 0;
    std::uint16_t dosDate = 0;
    std::uint16_t dosTime = 0;
    std::uint64_t prefixOffset = 0;
};

struct VolArchiveResult;

class VolArchive {
public:
    static constexpr std::uint64_t DefaultMaximumEntrySize = 256ULL * 1024 * 1024;
    static constexpr std::uint8_t StoredCompression = 2;

    static VolArchiveResult open(const std::filesystem::path& filePath);

    const std::filesystem::path& filePath() const noexcept;
    std::uint32_t programMask() const noexcept;
    std::uint8_t precedence() const noexcept;
    const std::vector<std::string>& directories() const noexcept;
    const std::vector<VolEntry>& entries() const noexcept;
    const VolEntry* find(std::string_view path) const;

    bool streamEntry(
        std::string_view path,
        std::ostream& output,
        std::string& error,
        std::uint64_t maximumBytes = DefaultMaximumEntrySize
    ) const;
    bool readEntry(
        std::string_view path,
        std::vector<std::byte>& output,
        std::string& error,
        std::uint64_t maximumBytes = DefaultMaximumEntrySize
    ) const;

private:
    std::filesystem::path filePath_;
    std::uint32_t programMask_ = 0;
    std::uint8_t precedence_ = 0;
    std::vector<std::string> directories_;
    std::vector<VolEntry> entries_;
    std::unordered_map<std::string, std::size_t> entryIndices_;

    bool copyEntry(
        const VolEntry& entry,
        const std::function<bool(const char*, std::size_t)>& writeChunk,
        std::string& error
    ) const;
};

struct VolArchiveResult {
    std::optional<VolArchive> archive;
    std::string error;

    explicit operator bool() const noexcept {
        return archive.has_value();
    }
};

} // namespace es2
