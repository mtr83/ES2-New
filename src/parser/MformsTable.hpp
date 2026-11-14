#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace es2 {

struct MformsCoordinatePair {
    std::int16_t first = 0;
    std::int16_t second = 0;
};

struct MformsTableResult;

class MformsTable {
public:
    static constexpr std::size_t PairsPerRecord = 7;

    static MformsTableResult parse(std::span<const std::byte> bytes);

    const std::vector<std::array<MformsCoordinatePair, PairsPerRecord>>&
    records() const noexcept;

private:
    std::vector<std::array<MformsCoordinatePair, PairsPerRecord>> records_;
};

struct MformsTableResult {
    std::optional<MformsTable> table;
    std::string error;

    explicit operator bool() const noexcept {
        return table.has_value();
    }
};

} // namespace es2
