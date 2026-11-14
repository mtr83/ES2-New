#pragma once

#include "parser/DbmBitmap.hpp"
#include "parser/DplPalette.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace es2 {

struct RgbaImage {
    std::uint16_t width = 0;
    std::uint16_t height = 0;
    std::vector<std::byte> pixels;
};

struct RgbaImageResult {
    std::optional<RgbaImage> image;
    std::string error;

    explicit operator bool() const noexcept {
        return image.has_value();
    }
};

RgbaImageResult decodePalettedBitmap(
    const BitmapImage& bitmap,
    const DplPalette& palette
);

} // namespace es2
