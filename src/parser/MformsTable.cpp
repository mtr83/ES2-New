#include "parser/MformsTable.hpp"

#include "core/BinaryReader.hpp"

#include <bit>
#include <utility>

namespace es2 {

MformsTableResult MformsTable::parse(std::span<const std::byte> bytes) {
    BinaryReader reader(bytes);
    std::uint16_t recordCount = 0;
    std::string error;
    if (!reader.readU16LE(recordCount, error)) {
        return {std::nullopt, "MFORMS table is shorter than its record-count header."};
    }

    constexpr std::uint64_t BytesPerRecord = PairsPerRecord * 2 * sizeof(std::uint16_t);
    if (static_cast<std::uint64_t>(recordCount) * BytesPerRecord != reader.remaining()) {
        return {std::nullopt, "MFORMS record count does not match the input length."};
    }

    MformsTable table;
    table.records_.reserve(recordCount);
    for (std::uint16_t recordIndex = 0; recordIndex < recordCount; ++recordIndex) {
        std::array<MformsCoordinatePair, PairsPerRecord> record{};
        for (auto& pair : record) {
            std::uint16_t first = 0;
            std::uint16_t second = 0;
            if (!reader.readU16LE(first, error) ||
                !reader.readU16LE(second, error)) {
                return {std::nullopt, error};
            }
            pair = {std::bit_cast<std::int16_t>(first),
                    std::bit_cast<std::int16_t>(second)};
        }
        table.records_.push_back(record);
    }
    return {std::move(table), {}};
}

const std::vector<std::array<MformsCoordinatePair, MformsTable::PairsPerRecord>>&
MformsTable::records() const noexcept {
    return records_;
}

} // namespace es2
