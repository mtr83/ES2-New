#pragma once

#include "parser/DtsShape.hpp"

#include <optional>
#include <string>
#include <vector>

namespace es2 {

struct DtsPreviewLine {
    float startX = 0.0F;
    float startY = 0.0F;
    float endX = 0.0F;
    float endY = 0.0F;
};

struct DtsPreviewResult {
    std::optional<std::vector<DtsPreviewLine>> lines;
    std::string error;

    explicit operator bool() const noexcept {
        return lines.has_value();
    }
};

DtsPreviewResult makeDtsWireframePreview(
    const DtsShapeSummary& shape,
    float rotationRadians = 0.0F,
    float zoom = 1.0F
);

} // namespace es2
