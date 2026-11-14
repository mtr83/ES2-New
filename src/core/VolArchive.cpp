#include "core/VolArchive.hpp"

#include "core/BinaryReader.hpp"

#include <algorithm>
#include <array>
#include <cstring>
#include <fstream>
#include <functional>
#include <limits>
#include <new>
#include <span>
#include <stdexcept>
#include <system_error>
#include <utility>

namespace es2 {
namespace {

constexpr std::size_t HeaderSize = 12;
constexpr std::size_t EntryRecordSize = 18;
constexpr std::size_t EntryNameSize = 13;
constexpr std::size_t EntryPrefixSize = 9;
constexpr std::size_t EntryTrailerSize = 1;
constexpr std::size_t StreamChunkSize = 64 * 1024;

std::string lookupKey(std::string_view path) {
    std::string key;
    key.reserve(path.size());
    for (const char character : path) {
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

bool readExact(
    std::ifstream& input,
    std::span<std::byte> bytes,
    const std::string& context,
    std::string& error
) {
    if (bytes.empty()) {
        return true;
    }
    input.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    if (input.gcount() != static_cast<std::streamsize>(bytes.size())) {
        error = "Unexpected end of file while reading " + context + ".";
        return false;
    }
    return true;
}

bool readBytesAt(
    std::ifstream& input,
    std::uint64_t offset,
    std::span<std::byte> bytes,
    const std::string& context,
    std::string& error
) {
    if (offset > static_cast<std::uint64_t>(std::numeric_limits<std::streamoff>::max())) {
        error = "File offset is not representable while reading " + context + ".";
        return false;
    }
    input.clear();
    input.seekg(static_cast<std::streamoff>(offset), std::ios::beg);
    if (!input) {
        error = "Cannot seek to " + context + ".";
        return false;
    }
    return readExact(input, bytes, context, error);
}

bool readVolumeDirectory(
    std::span<const std::byte> bytes,
    std::uint8_t directoryCount,
    std::vector<std::string>& directories,
    std::string& error
) {
    BinaryReader reader(bytes);
    directories.reserve(directoryCount);

    for (std::uint16_t index = 0; index < directoryCount; ++index) {
        std::string directory;
        bool terminated = false;
        while (reader.remaining() > 0) {
            std::uint8_t character = 0;
            if (!reader.readU8(character, error)) {
                return false;
            }
            if (character == 0) {
                terminated = true;
                break;
            }
            if (character < 0x20 || character > 0x7e) {
                error = "VOL directory names must use printable ASCII.";
                return false;
            }
            directory.push_back(static_cast<char>(character));
        }

        if (!terminated || directory.size() < 2 || directory.back() != '\\') {
            error = "VOL directory list contains an invalid or unterminated path.";
            return false;
        }
        const std::string_view component(directory.data(), directory.size() - 1);
        if (component == "." || component == ".." ||
            component.find_first_of("\\/:") != std::string_view::npos) {
            error = "VOL directory path contains an unsupported path component.";
            return false;
        }
        directories.push_back(std::move(directory));
    }

    if (reader.remaining() != 0) {
        error = "VOL directory-list byte size does not match its directory count.";
        return false;
    }
    return true;
}

bool decodeEntryName(
    std::span<const std::byte> bytes,
    std::string& name,
    std::string& error
) {
    std::size_t length = 0;
    while (length < bytes.size() && bytes[length] != std::byte{0}) {
        const auto character = std::to_integer<unsigned char>(bytes[length]);
        if (character < 0x20 || character > 0x7e) {
            error = "VOL entry names must use printable ASCII.";
            return false;
        }
        const char ch = static_cast<char>(character);
        if (ch == '/' || ch == '\\' || ch == ':') {
            error = "VOL entry name contains a path separator.";
            return false;
        }
        ++length;
    }
    if (length == 0 || length == bytes.size()) {
        error = "VOL entry name is empty or is not NUL-terminated.";
        return false;
    }
    name.assign(reinterpret_cast<const char*>(bytes.data()), length);
    return true;
}

} // namespace

VolArchiveResult VolArchive::open(const std::filesystem::path& filePath) {
    std::error_code ec;
    const auto fileSize = std::filesystem::file_size(filePath, ec);
    if (ec) {
        return {std::nullopt, "Cannot inspect VOL archive '" + filePath.string() +
                                  "': " + ec.message()};
    }
    if (fileSize < HeaderSize) {
        return {std::nullopt, "VOL archive '" + filePath.string() + "' is shorter than its header."};
    }
    if (fileSize > static_cast<std::uint64_t>(std::numeric_limits<std::streamoff>::max())) {
        return {std::nullopt, "VOL archive is too large for this platform's file stream."};
    }

    std::ifstream input(filePath, std::ios::binary);
    if (!input) {
        return {std::nullopt, "Cannot open VOL archive '" + filePath.string() + "'."};
    }

    std::array<std::byte, HeaderSize> headerBytes{};
    std::string error;
    if (!readExact(input, headerBytes, "VOL header", error)) {
        return {std::nullopt, filePath.string() + ": " + error};
    }

    if (headerBytes[0] != std::byte{'V'} ||
        headerBytes[1] != std::byte{'O'} ||
        headerBytes[2] != std::byte{'L'} ||
        headerBytes[3] != std::byte{'N'}) {
        return {std::nullopt, "VOL archive '" + filePath.string() + "' has an invalid signature."};
    }

    BinaryReader headerReader(std::span<const std::byte>(headerBytes).subspan(4));
    VolArchive archive;
    archive.filePath_ = filePath;
    std::uint16_t directoryListSize = 0;
    std::uint8_t directoryCount = 0;
    if (!headerReader.readU32LE(archive.programMask_, error) ||
        !headerReader.readU8(archive.precedence_, error) ||
        !headerReader.readU8(directoryCount, error) ||
        !headerReader.readU16LE(directoryListSize, error)) {
        return {std::nullopt, filePath.string() + ": " + error};
    }

    std::vector<std::byte> directoryBytes(directoryListSize);
    if (!readExact(input, directoryBytes, "VOL directory list", error)) {
        return {std::nullopt, filePath.string() + ": " + error};
    }
    if (!readVolumeDirectory(directoryBytes, directoryCount, archive.directories_, error)) {
        return {std::nullopt, filePath.string() + ": " + error};
    }

    std::array<std::byte, 6> tableHeaderBytes{};
    if (!readExact(input, tableHeaderBytes, "VOL entry-table header", error)) {
        return {std::nullopt, filePath.string() + ": " + error};
    }
    BinaryReader tableHeaderReader(tableHeaderBytes);
    std::uint16_t entryCount = 0;
    std::int32_t entryTableSize = 0;
    if (!tableHeaderReader.readU16LE(entryCount, error) ||
        !tableHeaderReader.readI32LE(entryTableSize, error)) {
        return {std::nullopt, filePath.string() + ": " + error};
    }

    const auto expectedTableSize =
        static_cast<std::uint64_t>(entryCount) * EntryRecordSize;
    if (entryTableSize < 0 ||
        static_cast<std::uint64_t>(entryTableSize) != expectedTableSize) {
        return {std::nullopt, "VOL entry-table size does not match its entry count."};
    }

    const auto tableOffset = HeaderSize + static_cast<std::uint64_t>(directoryListSize) + 6;
    const auto dataStart = tableOffset + expectedTableSize;
    if (dataStart > fileSize) {
        return {std::nullopt, "VOL entry table extends beyond the archive."};
    }

    std::vector<std::byte> tableBytes(static_cast<std::size_t>(expectedTableSize));
    if (!readExact(input, tableBytes, "VOL entry table", error)) {
        return {std::nullopt, filePath.string() + ": " + error};
    }

    BinaryReader tableReader(tableBytes);
    archive.entries_.reserve(entryCount);
    archive.entryIndices_.reserve(entryCount);
    for (std::uint32_t index = 0; index < entryCount; ++index) {
        std::span<const std::byte> nameBytes;
        if (!tableReader.readBytes(EntryNameSize, nameBytes, error)) {
            return {std::nullopt, filePath.string() + ": " + error};
        }

        VolEntry entry;
        std::string name;
        std::uint32_t prefixOffset = 0;
        if (!decodeEntryName(nameBytes, name, error) ||
            !tableReader.readU8(entry.directoryIndex, error) ||
            !tableReader.readU32LE(prefixOffset, error)) {
            return {std::nullopt, filePath.string() + ": " + error};
        }
        entry.prefixOffset = prefixOffset;
        if (entry.directoryIndex >= archive.directories_.size()) {
            return {std::nullopt, "VOL entry references a directory index outside the directory list."};
        }

        const auto& directory = archive.directories_[entry.directoryIndex];
        entry.path.reserve(directory.size() + name.size());
        entry.path.append(directory, 0, directory.size() - 1);
        entry.path.push_back('/');
        entry.path += name;
        const auto key = lookupKey(entry.path);
        if (!archive.entryIndices_.emplace(key, archive.entries_.size()).second) {
            return {std::nullopt, "VOL archive contains duplicate case-insensitive entry path '" +
                                      entry.path + "'."};
        }
        archive.entries_.push_back(std::move(entry));
    }

    if (tableReader.remaining() != 0) {
        return {std::nullopt, "VOL entry-table parser did not consume the declared table."};
    }

    struct EntryRange {
        std::uint64_t begin;
        std::uint64_t end;
    };
    std::vector<EntryRange> ranges;
    ranges.reserve(archive.entries_.size());
    for (std::size_t index = 0; index < archive.entries_.size(); ++index) {
        auto& entry = archive.entries_[index];
        if (entry.prefixOffset < dataStart ||
            entry.prefixOffset > fileSize ||
            fileSize - entry.prefixOffset < EntryPrefixSize + EntryTrailerSize) {
            return {std::nullopt, "VOL entry '" + entry.path + "' has an out-of-range data offset."};
        }
        if (entry.prefixOffset > static_cast<std::uint64_t>(
                                     std::numeric_limits<std::streamoff>::max())) {
            return {std::nullopt, "VOL entry offset cannot be represented by this platform."};
        }

        std::array<std::byte, EntryPrefixSize> prefixBytes{};
        if (!readBytesAt(input, entry.prefixOffset, prefixBytes, "entry prefix", error)) {
            return {std::nullopt, filePath.string() + ": " + error};
        }
        BinaryReader prefixReader(prefixBytes);
        std::int32_t contentSize = 0;
        if (!prefixReader.readU8(entry.compressionType, error) ||
            !prefixReader.readI32LE(contentSize, error) ||
            !prefixReader.readU16LE(entry.dosDate, error) ||
            !prefixReader.readU16LE(entry.dosTime, error)) {
            return {std::nullopt, filePath.string() + ": " + error};
        }
        if (entry.compressionType != StoredCompression) {
            return {std::nullopt, "VOL entry '" + entry.path +
                                      "' uses unsupported compression type " +
                                      std::to_string(entry.compressionType) + "."};
        }
        if (contentSize < 0) {
            return {std::nullopt, "VOL entry '" + entry.path + "' has a negative content size."};
        }
        entry.contentSize = static_cast<std::uint32_t>(contentSize);

        const auto remaining = fileSize - entry.prefixOffset;
        const auto totalSize = static_cast<std::uint64_t>(EntryPrefixSize) +
                               entry.contentSize + EntryTrailerSize;
        if (totalSize > remaining) {
            return {std::nullopt, "VOL entry '" + entry.path +
                                      "' extends beyond the end of the archive."};
        }
        ranges.push_back({entry.prefixOffset, entry.prefixOffset + totalSize});
    }

    std::sort(ranges.begin(), ranges.end(), [](const EntryRange& left, const EntryRange& right) {
        return left.begin < right.begin;
    });
    if (!ranges.empty() && ranges.front().begin != dataStart) {
        return {std::nullopt, "VOL entry data does not begin immediately after the entry table."};
    }
    for (std::size_t index = 1; index < ranges.size(); ++index) {
        if (ranges[index].begin < ranges[index - 1].end) {
            return {std::nullopt, "VOL archive contains overlapping entry payloads."};
        }
        if (ranges[index].begin != ranges[index - 1].end) {
            return {std::nullopt, "VOL archive contains an unexpected gap between entries."};
        }
    }
    if (!ranges.empty() && ranges.back().end != fileSize) {
        return {std::nullopt, "VOL archive has unindexed bytes after its final entry."};
    }
    if (ranges.empty() && dataStart != fileSize) {
        return {std::nullopt, "Empty VOL archive contains unexpected trailing data."};
    }

    return {std::move(archive), {}};
}

const std::filesystem::path& VolArchive::filePath() const noexcept {
    return filePath_;
}

std::uint32_t VolArchive::programMask() const noexcept {
    return programMask_;
}

std::uint8_t VolArchive::precedence() const noexcept {
    return precedence_;
}

const std::vector<std::string>& VolArchive::directories() const noexcept {
    return directories_;
}

const std::vector<VolEntry>& VolArchive::entries() const noexcept {
    return entries_;
}

const VolEntry* VolArchive::find(std::string_view path) const {
    const auto found = entryIndices_.find(lookupKey(path));
    if (found == entryIndices_.end()) {
        return nullptr;
    }
    return &entries_[found->second];
}

bool VolArchive::copyEntry(
    const VolEntry& entry,
    const std::function<bool(const char*, std::size_t)>& writeChunk,
    std::string& error
) const {
    std::ifstream input(filePath_, std::ios::binary);
    if (!input) {
        error = "Cannot open VOL archive '" + filePath_.string() + "'.";
        return false;
    }

    std::array<std::byte, EntryPrefixSize> prefixBytes{};
    if (!readBytesAt(input, entry.prefixOffset, prefixBytes, "entry prefix", error)) {
        return false;
    }
    BinaryReader prefixReader(prefixBytes);
    std::uint8_t compressionType = 0;
    std::int32_t contentSize = 0;
    std::uint16_t dosDate = 0;
    std::uint16_t dosTime = 0;
    if (!prefixReader.readU8(compressionType, error) ||
        !prefixReader.readI32LE(contentSize, error) ||
        !prefixReader.readU16LE(dosDate, error) ||
        !prefixReader.readU16LE(dosTime, error)) {
        return false;
    }
    if (compressionType != entry.compressionType ||
        contentSize < 0 ||
        static_cast<std::uint32_t>(contentSize) != entry.contentSize ||
        dosDate != entry.dosDate ||
        dosTime != entry.dosTime) {
        error = "VOL entry metadata changed after the archive was indexed.";
        return false;
    }

    input.clear();
    input.seekg(static_cast<std::streamoff>(entry.prefixOffset + EntryPrefixSize), std::ios::beg);
    if (!input) {
        error = "Cannot seek to VOL entry content.";
        return false;
    }

    std::array<char, StreamChunkSize> buffer{};
    std::uint64_t remaining = entry.contentSize;
    char lastByte = 0;
    while (remaining > 0) {
        const auto chunkSize = static_cast<std::size_t>(
            std::min<std::uint64_t>(remaining, buffer.size())
        );
        input.read(buffer.data(), static_cast<std::streamsize>(chunkSize));
        if (input.gcount() != static_cast<std::streamsize>(chunkSize)) {
            error = "Unexpected end of file while reading VOL entry '" + entry.path + "'.";
            return false;
        }
        lastByte = buffer[chunkSize - 1];
        if (!writeChunk(buffer.data(), chunkSize)) {
            if (error.empty()) {
                error = "Output stream rejected VOL entry '" + entry.path + "'.";
            }
            return false;
        }
        remaining -= chunkSize;
    }

    char trailer = 0;
    input.read(&trailer, 1);
    if (input.gcount() != 1) {
        error = "Missing trailer after VOL entry '" + entry.path + "'.";
        return false;
    }
    if (entry.contentSize > 0 && trailer != lastByte) {
        error = "VOL entry '" + entry.path + "' has an invalid trailing byte.";
        return false;
    }

    error.clear();
    return true;
}

bool VolArchive::streamEntry(
    std::string_view path,
    std::ostream& output,
    std::string& error,
    std::uint64_t maximumBytes
) const {
    const auto* entry = find(path);
    if (entry == nullptr) {
        error = "VOL archive does not contain entry '" + std::string(path) + "'.";
        return false;
    }
    if (entry->contentSize > maximumBytes) {
        error = "VOL entry '" + entry->path + "' exceeds the configured read limit.";
        return false;
    }
    return copyEntry(*entry, [&output, &error](const char* data, std::size_t size) {
        output.write(data, static_cast<std::streamsize>(size));
        if (!output) {
            error = "Output stream rejected VOL entry data.";
            return false;
        }
        return true;
    }, error);
}

bool VolArchive::readEntry(
    std::string_view path,
    std::vector<std::byte>& output,
    std::string& error,
    std::uint64_t maximumBytes
) const {
    const auto* entry = find(path);
    if (entry == nullptr) {
        error = "VOL archive does not contain entry '" + std::string(path) + "'.";
        return false;
    }
    if (entry->contentSize > maximumBytes ||
        entry->contentSize > std::numeric_limits<std::size_t>::max()) {
        error = "VOL entry '" + entry->path + "' exceeds the configured read limit.";
        return false;
    }

    std::vector<std::byte> result;
    try {
        result.resize(entry->contentSize);
    } catch (const std::bad_alloc&) {
        error = "Insufficient memory to read VOL entry '" + entry->path + "'.";
        return false;
    } catch (const std::length_error&) {
        error = "VOL entry '" + entry->path + "' exceeds the vector size limit.";
        return false;
    }
    std::size_t written = 0;
    if (!copyEntry(*entry, [&result, &written, &error](const char* data, std::size_t size) {
            if (size > result.size() - written) {
                error = "VOL entry content exceeded its declared size.";
                return false;
            }
            std::memcpy(result.data() + written, data, size);
            written += size;
            return true;
        }, error)) {
        return false;
    }
    if (written != result.size()) {
        error = "VOL entry content was shorter than its declared size.";
        return false;
    }
    output = std::move(result);
    return true;
}

} // namespace es2
