#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace es2 {

struct BitmapImage {
    std::uint16_t height = 0;
    std::uint16_t width = 0;
    std::uint8_t bitsPerPixel = 0;
    std::uint8_t flags = 0;
    std::uint8_t compressionType = 0;
    std::vector<std::byte> pixels;
};

struct DbmBitmapResult;
struct DbaBitmapArrayResult;

class DbmBitmap {
public:
    static constexpr std::size_t MaximumPixelBytes = 16 * 1024 * 1024;
    static constexpr std::size_t MaximumArrayPixelBytes = 64 * 1024 * 1024;
    static constexpr std::uint32_t MaximumArrayBitmapCount = 4096;

    static DbmBitmapResult parse(std::span<const std::byte> bytes);
};

class DbaBitmapArray {
public:
    static DbaBitmapArrayResult parse(std::span<const std::byte> bytes);
};

struct DbmBitmapResult {
    std::optional<BitmapImage> bitmap;
    std::string error;

    explicit operator bool() const noexcept {
        return bitmap.has_value();
    }
};

struct DbaBitmapArrayResult {
    std::optional<std::vector<BitmapImage>> bitmaps;
    std::string error;

    explicit operator bool() const noexcept {
        return bitmaps.has_value();
    }
};

} // namespace es2
