#include "core/BinaryReader.hpp"

#include <bit>

namespace es2 {

BinaryReader::BinaryReader(std::span<const std::byte> bytes)
    : bytes_(bytes) {}

std::uint64_t BinaryReader::position() const noexcept {
    return position_;
}

std::uint64_t BinaryReader::size() const noexcept {
    return bytes_.size();
}

std::uint64_t BinaryReader::remaining() const noexcept {
    return bytes_.size() - position_;
}

bool BinaryReader::seek(std::uint64_t position, std::string& error) {
    if (position > bytes_.size()) {
        error = "Binary seek is outside the input buffer.";
        return false;
    }
    position_ = static_cast<std::size_t>(position);
    error.clear();
    return true;
}

bool BinaryReader::skip(std::uint64_t count, std::string& error) {
    if (count > remaining()) {
        error = "Binary skip exceeds the remaining input.";
        return false;
    }
    position_ += static_cast<std::size_t>(count);
    error.clear();
    return true;
}

bool BinaryReader::readBytes(
    std::size_t count,
    std::span<const std::byte>& bytes,
    std::string& error
) {
    if (count > remaining()) {
        error = "Binary read exceeds the remaining input.";
        return false;
    }
    bytes = bytes_.subspan(position_, count);
    position_ += count;
    error.clear();
    return true;
}

bool BinaryReader::readU8(std::uint8_t& value, std::string& error) {
    std::span<const std::byte> bytes;
    if (!readBytes(1, bytes, error)) {
        return false;
    }
    value = std::to_integer<std::uint8_t>(bytes.front());
    return true;
}

bool BinaryReader::readU16LE(std::uint16_t& value, std::string& error) {
    std::span<const std::byte> bytes;
    if (!readBytes(2, bytes, error)) {
        return false;
    }
    value = static_cast<std::uint16_t>(std::to_integer<std::uint8_t>(bytes[0])) |
            static_cast<std::uint16_t>(
                static_cast<std::uint16_t>(std::to_integer<std::uint8_t>(bytes[1])) << 8
            );
    return true;
}

bool BinaryReader::readU32LE(std::uint32_t& value, std::string& error) {
    std::span<const std::byte> bytes;
    if (!readBytes(4, bytes, error)) {
        return false;
    }
    value = static_cast<std::uint32_t>(std::to_integer<std::uint8_t>(bytes[0])) |
            (static_cast<std::uint32_t>(std::to_integer<std::uint8_t>(bytes[1])) << 8) |
            (static_cast<std::uint32_t>(std::to_integer<std::uint8_t>(bytes[2])) << 16) |
            (static_cast<std::uint32_t>(std::to_integer<std::uint8_t>(bytes[3])) << 24);
    return true;
}

bool BinaryReader::readI32LE(std::int32_t& value, std::string& error) {
    std::uint32_t unsignedValue = 0;
    if (!readU32LE(unsignedValue, error)) {
        return false;
    }
    value = std::bit_cast<std::int32_t>(unsignedValue);
    return true;
}

} // namespace es2
