#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace es2 {

struct PaletteColor {
    std::uint8_t red = 0;
    std::uint8_t green = 0;
    std::uint8_t blue = 0;
    std::uint8_t flags = 0;
};

struct PaletteRamp {
    std::vector<std::uint16_t> colorIndices;
};

struct DplPaletteResult;

class DplPalette {
public:
    static constexpr std::size_t ColorCount = 256;
    static constexpr std::uint16_t MaximumRampCount = 256;
    static constexpr std::uint16_t MaximumRampLength = 256;

    static DplPaletteResult parse(std::span<const std::byte> bytes);

    const std::vector<PaletteColor>& colors() const noexcept;
    const std::vector<PaletteRamp>& ramps() const noexcept;
    std::uint16_t unknownHeaderField() const noexcept;
    std::uint16_t rampTableBase() const noexcept;

private:
    std::vector<PaletteColor> colors_;
    std::vector<PaletteRamp> ramps_;
    std::uint16_t unknownHeaderField_ = 0;
    std::uint16_t rampTableBase_ = 0;
};

struct DplPaletteResult {
    std::optional<DplPalette> palette;
    std::string error;

    explicit operator bool() const noexcept {
        return palette.has_value();
    }
};

} // namespace es2
