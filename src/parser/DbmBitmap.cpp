#include "parser/DbmBitmap.hpp"

#include "core/BinaryReader.hpp"

#include <algorithm>
#include <array>
#include <string>
#include <string_view>
#include <utility>

namespace es2 {
namespace {

constexpr std::array<std::byte, 4> BitmapTag{
    std::byte{0x0e}, std::byte{0x00}, std::byte{0x28}, std::byte{0x00}
};
constexpr std::array<std::byte, 4> ArrayTag{
    std::byte{0x01}, std::byte{0x00}, std::byte{0x28}, std::byte{0x00}
};

bool readTag(
    BinaryReader& reader,
    const std::array<std::byte, 4>& expected,
    std::string_view type,
    std::string& error
) {
    std::span<const std::byte> tag;
    if (!reader.readBytes(expected.size(), tag, error)) {
        return false;
    }
    if (!std::equal(tag.begin(), tag.end(), expected.begin())) {
        error = "DBM/DBA contains an unsupported " + std::string(type) + " signature.";
        return false;
    }
    return true;
}

bool readBitmapRecord(
    BinaryReader& reader,
    BitmapImage& bitmap,
    std::size_t maximumPixelBytes,
    std::string& error
) {
    if (!readTag(reader, BitmapTag, "bitmap", error)) {
        return false;
    }

    std::uint32_t bodySize = 0;
    if (!reader.readU32LE(bodySize, error)) {
        return false;
    }
    if (bodySize < 13) {
        error = "DBM bitmap body is shorter than its fixed header.";
        return false;
    }

    const auto alignedBodySize =
        static_cast<std::uint64_t>(bodySize) + (bodySize & 1U);
    if (alignedBodySize > reader.remaining()) {
        error = "DBM bitmap body or alignment byte is truncated.";
        return false;
    }

    std::span<const std::byte> bodyBytes;
    if (!reader.readBytes(bodySize, bodyBytes, error)) {
        return false;
    }
    BinaryReader body(bodyBytes);
    std::uint32_t pixelBytes = 0;
    std::uint16_t embeddedColorCount = 0;
    if (!body.readU16LE(bitmap.height, error) ||
        !body.readU16LE(bitmap.width, error) ||
        !body.readU8(bitmap.bitsPerPixel, error) ||
        !body.readU8(bitmap.flags, error) ||
        !body.readU8(bitmap.compressionType, error) ||
        !body.readU32LE(pixelBytes, error) ||
        !body.readU16LE(embeddedColorCount, error)) {
        return false;
    }

    if (bitmap.width == 0 || bitmap.height == 0) {
        error = "DBM bitmap dimensions must be nonzero.";
        return false;
    }
    const auto expectedPixelBytes =
        static_cast<std::uint64_t>(bitmap.width) * bitmap.height;
    if (expectedPixelBytes > maximumPixelBytes) {
        error = "DBM bitmap exceeds the supported decoded pixel limit.";
        return false;
    }
    if (pixelBytes != expectedPixelBytes) {
        error = "DBM bitmap pixel length does not match its dimensions.";
        return false;
    }
    if (bitmap.bitsPerPixel != 8 || bitmap.flags != 0 ||
        bitmap.compressionType != 0 || embeddedColorCount != 0) {
        error = "DBM bitmap uses an unsupported depth, flags, compression, or embedded palette.";
        return false;
    }
    if (body.remaining() != pixelBytes) {
        error = "DBM bitmap body length does not match its pixel data.";
        return false;
    }

    std::span<const std::byte> pixels;
    if (!body.readBytes(pixelBytes, pixels, error)) {
        return false;
    }
    bitmap.pixels.assign(pixels.begin(), pixels.end());

    if ((bodySize & 1U) != 0) {
        std::uint8_t padding = 0;
        if (!reader.readU8(padding, error)) {
            return false;
        }
        if (padding != 0) {
            error = "DBM bitmap alignment byte is nonzero.";
            return false;
        }
    }
    return true;
}

bool readObjectHeader(
    BinaryReader& reader,
    const std::array<std::byte, 4>& tag,
    std::uint32_t& bodySize,
    std::string_view type,
    std::string& error
) {
    if (!readTag(reader, tag, type, error) ||
        !reader.readU32LE(bodySize, error)) {
        return false;
    }
    if (bodySize != reader.remaining()) {
        error = "DBM/DBA " + std::string(type) +
                " body size does not match the input length.";
        return false;
    }
    return true;
}

} // namespace

DbmBitmapResult DbmBitmap::parse(std::span<const std::byte> bytes) {
    BinaryReader reader(bytes);
    std::string error;
    BitmapImage bitmap;
    if (!readBitmapRecord(reader, bitmap, MaximumPixelBytes, error)) {
        return {std::nullopt, std::move(error)};
    }
    if (reader.remaining() != 0) {
        return {std::nullopt, "DBM bitmap contains unparsed trailing bytes."};
    }
    return {std::move(bitmap), {}};
}

DbaBitmapArrayResult DbaBitmapArray::parse(std::span<const std::byte> bytes) {
    BinaryReader reader(bytes);
    std::uint32_t bodySize = 0;
    std::string error;
    if (!readObjectHeader(reader, ArrayTag, bodySize, "array", error)) {
        return {std::nullopt, std::move(error)};
    }

    std::uint32_t bitmapCount = 0;
    if (!reader.readU32LE(bitmapCount, error)) {
        return {std::nullopt, std::move(error)};
    }
    if (bitmapCount > DbmBitmap::MaximumArrayBitmapCount) {
        return {std::nullopt, "DBA bitmap array exceeds the supported bitmap count."};
    }
    if (static_cast<std::uint64_t>(bitmapCount) * 21 > reader.remaining()) {
        return {std::nullopt, "DBA bitmap array is too short for its declared bitmap count."};
    }

    std::vector<BitmapImage> bitmaps;
    bitmaps.reserve(bitmapCount);
    auto remainingPixelBudget = DbmBitmap::MaximumArrayPixelBytes;
    for (std::uint32_t index = 0; index < bitmapCount; ++index) {
        BitmapImage bitmap;
        if (!readBitmapRecord(reader, bitmap, remainingPixelBudget, error)) {
            return {std::nullopt, "DBA bitmap " + std::to_string(index) + ": " + error};
        }
        remainingPixelBudget -= bitmap.pixels.size();
        bitmaps.push_back(std::move(bitmap));
    }
    if (reader.remaining() != 0) {
        return {std::nullopt, "DBA bitmap array contains unparsed trailing bytes."};
    }
    return {std::move(bitmaps), {}};
}

} // namespace es2
