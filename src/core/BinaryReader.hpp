#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>

namespace es2 {

class BinaryReader {
public:
    explicit BinaryReader(std::span<const std::byte> bytes);

    std::uint64_t position() const noexcept;
    std::uint64_t size() const noexcept;
    std::uint64_t remaining() const noexcept;

    bool seek(std::uint64_t position, std::string& error);
    bool skip(std::uint64_t count, std::string& error);
    bool readBytes(std::size_t count, std::span<const std::byte>& bytes, std::string& error);
    bool readU8(std::uint8_t& value, std::string& error);
    bool readU16LE(std::uint16_t& value, std::string& error);
    bool readU32LE(std::uint32_t& value, std::string& error);
    bool readI32LE(std::int32_t& value, std::string& error);

private:
    std::span<const std::byte> bytes_;
    std::size_t position_ = 0;
};

} // namespace es2
