#include "render/DtsWireframePreview.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <string>
#include <utility>

namespace es2 {
namespace {

using ProjectedPoint = std::array<float, 2>;

ProjectedPoint projectPoint(
    const std::array<std::int16_t, 3>& point,
    float cosine,
    float sine
) {
    const auto sourceX = static_cast<float>(point[0]);
    const auto sourceY = static_cast<float>(point[1]);
    const auto z = static_cast<float>(point[2]);
    const auto x = sourceX * cosine - sourceY * sine;
    const auto y = sourceX * sine + sourceY * cosine;
    return {x - y, z - (x + y) * 0.5F};
}

} // namespace

DtsPreviewResult makeDtsWireframePreview(
    const DtsShapeSummary& shape,
    float rotationRadians,
    float zoom
) {
    if (!std::isfinite(rotationRadians) || !std::isfinite(zoom) || zoom <= 0.0F) {
        return {std::nullopt,
                "DTS preview rotation must be finite and zoom must be finite and positive."};
    }
    const auto cosine = std::cos(rotationRadians);
    const auto sine = std::sin(rotationRadians);
    std::vector<std::array<ProjectedPoint, 2>> projectedLines;
    ProjectedPoint minimum{
        std::numeric_limits<float>::max(),
        std::numeric_limits<float>::max()
    };
    ProjectedPoint maximum{
        std::numeric_limits<float>::lowest(),
        std::numeric_limits<float>::lowest()
    };

    for (const auto& group : shape.groups) {
        for (const auto& polygon : group.polygons) {
            if (polygon.cornerCount < 2 || polygon.cornerCount > 8 ||
                static_cast<std::size_t>(polygon.firstVertexIndex) + polygon.cornerCount >
                    group.vertexIndices.size()) {
                return {std::nullopt, "DTS preview polygon has an invalid corner span."};
            }

            std::array<ProjectedPoint, 8> corners{};
            for (std::size_t corner = 0; corner < polygon.cornerCount; ++corner) {
                const auto pointIndex =
                    group.vertexIndices[static_cast<std::size_t>(polygon.firstVertexIndex) +
                                        corner];
                if (pointIndex >= group.rawPointCoordinates.size()) {
                    return {std::nullopt, "DTS preview polygon references a missing point."};
                }
                corners[corner] =
                    projectPoint(group.rawPointCoordinates[pointIndex], cosine, sine);
            }

            for (std::size_t corner = 0; corner < polygon.cornerCount; ++corner) {
                const auto& start = corners[corner];
                const auto& end = corners[(corner + 1) % polygon.cornerCount];
                projectedLines.push_back({start, end});
                for (const auto& point : {start, end}) {
                    minimum[0] = std::min(minimum[0], point[0]);
                    minimum[1] = std::min(minimum[1], point[1]);
                    maximum[0] = std::max(maximum[0], point[0]);
                    maximum[1] = std::max(maximum[1], point[1]);
                }
            }
        }
    }

    if (projectedLines.empty()) {
        return {std::vector<DtsPreviewLine>{}, {}};
    }

    const auto width = maximum[0] - minimum[0];
    const auto height = maximum[1] - minimum[1];
    const auto extent = std::max(width, height);
    if (extent <= 0.0F) {
        return {std::vector<DtsPreviewLine>{}, {}};
    }
    constexpr float Margin = 0.08F;
    const auto scale = (1.0F - Margin * 2.0F) / extent;
    const auto centerX = (minimum[0] + maximum[0]) * 0.5F;
    const auto centerY = (minimum[1] + maximum[1]) * 0.5F;

    std::vector<DtsPreviewLine> result;
    result.reserve(projectedLines.size());
    for (const auto& line : projectedLines) {
        const DtsPreviewLine previewLine{
            0.5F + (line[0][0] - centerX) * scale * zoom,
            0.5F - (line[0][1] - centerY) * scale * zoom,
            0.5F + (line[1][0] - centerX) * scale * zoom,
            0.5F - (line[1][1] - centerY) * scale * zoom
        };
        if (!std::isfinite(previewLine.startX) || !std::isfinite(previewLine.startY) ||
            !std::isfinite(previewLine.endX) || !std::isfinite(previewLine.endY)) {
            return {std::nullopt, "DTS preview zoom produces non-finite coordinates."};
        }
        result.push_back(previewLine);
    }
    return {std::move(result), {}};
}

} // namespace es2
