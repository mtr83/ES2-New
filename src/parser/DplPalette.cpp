#include "parser/DplPalette.hpp"

#include "core/BinaryReader.hpp"

#include <algorithm>
#include <array>
#include <string>
#include <utility>

namespace es2 {
namespace {

constexpr std::array<std::byte, 4> DplTag{
    std::byte{0x0f}, std::byte{0x00}, std::byte{0x28}, std::byte{0x00}
};

} // namespace

DplPaletteResult DplPalette::parse(std::span<const std::byte> bytes) {
    if (bytes.size() < 12) {
        return {std::nullopt, "DPL palette is shorter than its header."};
    }
    if (!std::equal(DplTag.begin(), DplTag.end(), bytes.begin())) {
        return {std::nullopt, "DPL palette has an unsupported signature."};
    }

    BinaryReader reader(bytes.subspan(4));
    std::uint32_t bodySize = 0;
    std::string error;
    if (!reader.readU32LE(bodySize, error)) {
        return {std::nullopt, error};
    }
    if (static_cast<std::uint64_t>(bodySize) != bytes.size() - 8) {
        return {std::nullopt, "DPL palette body size does not match the input length."};
    }

    std::uint16_t colorCount = 0;
    DplPalette palette;
    if (!reader.readU16LE(colorCount, error) ||
        !reader.readU16LE(palette.unknownHeaderField_, error)) {
        return {std::nullopt, error};
    }
    if (colorCount != ColorCount) {
        return {std::nullopt, "DPL palette has an unsupported color count."};
    }
    if (reader.remaining() < ColorCount * 4 + 4) {
        return {std::nullopt, "DPL palette is truncated before its color table or ramp header."};
    }

    palette.colors_.reserve(ColorCount);
    for (std::size_t index = 0; index < ColorCount; ++index) {
        PaletteColor color;
        if (!reader.readU8(color.red, error) ||
            !reader.readU8(color.green, error) ||
            !reader.readU8(color.blue, error) ||
            !reader.readU8(color.flags, error)) {
            return {std::nullopt, error};
        }
        palette.colors_.push_back(color);
    }

    std::uint16_t rampCount = 0;
    if (!reader.readU16LE(rampCount, error) ||
        !reader.readU16LE(palette.rampTableBase_, error)) {
        return {std::nullopt, error};
    }
    if (rampCount > MaximumRampCount) {
        return {std::nullopt, "DPL palette exceeds the supported ramp count."};
    }
    if (static_cast<std::uint64_t>(rampCount) * 2 > reader.remaining()) {
        return {std::nullopt, "DPL palette is truncated before its ramp records."};
    }

    palette.ramps_.reserve(rampCount);
    for (std::uint16_t rampIndex = 0; rampIndex < rampCount; ++rampIndex) {
        std::uint16_t rampLength = 0;
        if (!reader.readU16LE(rampLength, error)) {
            return {std::nullopt, error};
        }
        if (rampLength == 0 || rampLength > MaximumRampLength) {
            return {std::nullopt, "DPL palette contains an unsupported ramp length."};
        }
        if (static_cast<std::uint64_t>(rampLength) * 2 > reader.remaining()) {
            return {std::nullopt, "DPL palette is truncated inside a ramp record."};
        }

        PaletteRamp ramp;
        ramp.colorIndices.reserve(rampLength);
        for (std::uint16_t index = 0; index < rampLength; ++index) {
            std::uint16_t colorIndex = 0;
            if (!reader.readU16LE(colorIndex, error)) {
                return {std::nullopt, error};
            }
            if (colorIndex >= colorCount) {
                return {std::nullopt, "DPL ramp references a color outside the palette."};
            }
            ramp.colorIndices.push_back(colorIndex);
        }
        palette.ramps_.push_back(std::move(ramp));
    }
    if (reader.remaining() != 0) {
        return {std::nullopt, "DPL palette contains unparsed trailing bytes."};
    }

    return {std::move(palette), {}};
}

const std::vector<PaletteColor>& DplPalette::colors() const noexcept {
    return colors_;
}

const std::vector<PaletteRamp>& DplPalette::ramps() const noexcept {
    return ramps_;
}

std::uint16_t DplPalette::unknownHeaderField() const noexcept {
    return unknownHeaderField_;
}

std::uint16_t DplPalette::rampTableBase() const noexcept {
    return rampTableBase_;
}

} // namespace es2
