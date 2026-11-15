#pragma once

#include "parser/DtsAnimation.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace es2 {

struct DtsPolygon {
    std::uint16_t normalPointIndex = 0;
    std::uint16_t centerPointIndex = 0;
    std::uint16_t cornerCount = 0;
    std::uint16_t firstVertexIndex = 0;
    std::optional<std::uint16_t> surfaceIndex;
    std::optional<std::uint16_t> firstNormalIndex;
};

struct DtsGroupGeometry {
    std::vector<std::array<std::int16_t, 3>> rawPointCoordinates;
    std::vector<std::uint16_t> vertexIndices;
    std::vector<std::array<std::byte, 4>> surfaces;
    std::vector<DtsPolygon> polygons;
};

struct DtsBspPart {
    std::vector<std::array<std::byte, 14>> nodes;
    std::vector<std::uint16_t> auxiliaryWords;
};

struct DtsShapeSummary {
    std::size_t partObjectCount = 0;
    std::size_t pointCount = 0;
    std::size_t vertexIndexCount = 0;
    std::size_t polygonCount = 0;
    std::vector<DtsGroupGeometry> groups;
    std::vector<std::uint16_t> sequenceLengthWords;
    std::vector<std::array<std::byte, 32>> transformRecords;
    std::vector<DtsBspPart> bspParts;
    std::optional<DtsAnimation> animation;
};

struct DtsShapeResult;

class DtsShape {
public:
    static DtsShapeResult parseBody(
        std::span<const std::byte> body,
        bool includesAnimationList = false
    );
};

struct DtsShapeResult {
    std::optional<DtsShapeSummary> shape;
    std::string error;

    explicit operator bool() const noexcept {
        return shape.has_value();
    }
};

} // namespace es2
