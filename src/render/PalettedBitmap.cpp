#include "render/PalettedBitmap.hpp"

#include <cstdint>
#include <limits>
#include <utility>

namespace es2 {
namespace {

constexpr std::uint8_t MaximumPaletteComponent = 63;

std::byte expandSixBitComponent(std::uint8_t component) {
    return static_cast<std::byte>((component << 2) | (component >> 4));
}

} // namespace

RgbaImageResult decodePalettedBitmap(
    const BitmapImage& bitmap,
    const DplPalette& palette
) {
    if (bitmap.width == 0 || bitmap.height == 0 ||
        bitmap.bitsPerPixel != 8 || bitmap.flags != 0 ||
        bitmap.compressionType != 0) {
        return {std::nullopt, "Paletted bitmap has unsupported dimensions or encoding."};
    }
    if (palette.colors().size() != DplPalette::ColorCount) {
        return {std::nullopt, "Paletted bitmap requires a complete 256-color palette."};
    }

    const auto pixelCount = static_cast<std::uint64_t>(bitmap.width) * bitmap.height;
    if (pixelCount != bitmap.pixels.size() ||
        pixelCount > DbmBitmap::MaximumPixelBytes ||
        pixelCount > static_cast<std::uint64_t>(
                         std::numeric_limits<std::size_t>::max()) / 4) {
        return {std::nullopt, "Paletted bitmap pixel data has an invalid size."};
    }

    RgbaImage image;
    image.width = bitmap.width;
    image.height = bitmap.height;
    image.pixels.resize(static_cast<std::size_t>(pixelCount) * 4);
    for (std::size_t index = 0; index < bitmap.pixels.size(); ++index) {
        const auto colorIndex = std::to_integer<std::uint8_t>(bitmap.pixels[index]);
        const auto& color = palette.colors()[colorIndex];
        if (color.red > MaximumPaletteComponent ||
            color.green > MaximumPaletteComponent ||
            color.blue > MaximumPaletteComponent) {
            return {std::nullopt, "DPL palette component exceeds the observed 6-bit range."};
        }
        image.pixels[index * 4] = expandSixBitComponent(color.red);
        image.pixels[index * 4 + 1] = expandSixBitComponent(color.green);
        image.pixels[index * 4 + 2] = expandSixBitComponent(color.blue);
        image.pixels[index * 4 + 3] = std::byte{0xff};
    }
    return {std::move(image), {}};
}

} // namespace es2
