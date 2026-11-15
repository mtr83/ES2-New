#include "parser/DtsShape.hpp"

#include "core/BinaryReader.hpp"
#include "parser/DtsAnimation.hpp"

#include <algorithm>
#include <bit>
#include <cstdint>
#include <string>
#include <utility>

namespace es2 {
namespace {

constexpr std::uint32_t TSPolyTag = 0x00140001;
constexpr std::uint32_t TSSolidPolyTag = 0x00140002;
constexpr std::uint32_t TSShadePolyTag = 0x00140003;
constexpr std::uint32_t TSPartListTag = 0x00140007;
constexpr std::uint32_t TSGouraudPolyTag = 0x00140009;
constexpr std::uint32_t TSCellAnimPartTag = 0x0014000b;
constexpr std::uint32_t TSDetailPartTag = 0x0014000c;
constexpr std::uint32_t TSTexture4PolyTag = 0x0014000f;
constexpr std::uint32_t TSBitmapPartTag = 0x00140013;
constexpr std::uint32_t TSGroupTag = 0x00140014;
constexpr std::uint32_t TSBSPPartTag = 0x00140015;
constexpr std::uint32_t ANAnimListTag = 0x001e0002;

constexpr std::size_t MaximumNestedObjects = 65536;
constexpr std::size_t MaximumNestingDepth = 128;

struct ParseContext {
    DtsShapeSummary summary;
    std::size_t objectsRead = 0;
};

bool readPartPrefix(BinaryReader& reader, std::string& error) {
    return reader.skip(12, error);
}

bool readI16(BinaryReader& reader, std::int16_t& value, std::string& error) {
    std::uint16_t encoded = 0;
    if (!reader.readU16LE(encoded, error)) {
        return false;
    }
    value = std::bit_cast<std::int16_t>(encoded);
    return true;
}

bool parseObject(
    BinaryReader& reader,
    ParseContext& context,
    std::size_t depth,
    bool polygon,
    std::uint16_t pointCount,
    std::uint16_t indexCount,
    std::uint16_t surfaceCount,
    DtsGroupGeometry* geometry,
    std::string& error
);

bool parsePartListTail(
    BinaryReader& reader,
    ParseContext& context,
    std::size_t depth,
    std::uint16_t& childCount,
    std::string& error
) {
    if (!reader.readU16LE(childCount, error)) {
        return false;
    }
    if (childCount > reader.remaining() / 8) {
        error = "DTS part list count exceeds the remaining object headers.";
        return false;
    }
    for (std::uint16_t index = 0; index < childCount; ++index) {
        if (!parseObject(reader, context, depth + 1, false, 0, 0, 0, nullptr, error)) {
            error = "DTS part " + std::to_string(index) + ": " + error;
            return false;
        }
    }
    return true;
}

bool parsePolygonBody(
    std::uint32_t tag,
    BinaryReader& body,
    const std::uint16_t pointCount,
    const std::uint16_t indexCount,
    const std::uint16_t surfaceCount,
    DtsPolygon& polygon,
    std::string& error
) {
    if (!body.readU16LE(polygon.normalPointIndex, error) ||
        !body.readU16LE(polygon.centerPointIndex, error) ||
        !body.readU16LE(polygon.cornerCount, error) ||
        !body.readU16LE(polygon.firstVertexIndex, error)) {
        return false;
    }
    if (pointCount == 0 || polygon.normalPointIndex >= pointCount ||
        polygon.centerPointIndex >= pointCount) {
        error = "DTS polygon references a point outside its group.";
        return false;
    }
    if (polygon.cornerCount == 0 || polygon.cornerCount > 8 ||
        static_cast<std::uint32_t>(polygon.firstVertexIndex) + polygon.cornerCount >
            indexCount) {
        error = "DTS polygon has an invalid corner span.";
        return false;
    }

    if (tag != TSPolyTag) {
        std::uint16_t surfaceIndex = 0;
        if (!body.readU16LE(surfaceIndex, error)) {
            return false;
        }
        if (surfaceIndex >= surfaceCount) {
            error = "DTS polygon references a surface outside its group.";
            return false;
        }
        polygon.surfaceIndex = surfaceIndex;
    }
    if (tag == TSGouraudPolyTag) {
        std::uint16_t firstNormalIndex = 0;
        if (!body.readU16LE(firstNormalIndex, error)) {
            return false;
        }
        if (static_cast<std::uint32_t>(firstNormalIndex) + polygon.cornerCount >
            indexCount) {
            error = "DTS Gouraud polygon has an invalid normal-index span.";
            return false;
        }
        polygon.firstNormalIndex = firstNormalIndex;
    }
    if (body.remaining() != 0) {
        error = "DTS polygon body contains unparsed bytes.";
        return false;
    }
    return true;
}

bool parseGroupBody(
    BinaryReader& body,
    ParseContext& context,
    std::size_t depth,
    DtsGroupGeometry& geometry,
    std::string& error
) {
    if (!readPartPrefix(body, error)) {
        return false;
    }
    std::uint16_t indexCount = 0;
    std::uint16_t pointCount = 0;
    std::uint16_t surfaceCount = 0;
    std::uint16_t polygonCount = 0;
    if (!body.readU16LE(indexCount, error) ||
        !body.readU16LE(pointCount, error) ||
        !body.readU16LE(surfaceCount, error) ||
        !body.readU16LE(polygonCount, error)) {
        return false;
    }
    const auto fixedArrays = static_cast<std::uint64_t>(indexCount) * 2 +
                             static_cast<std::uint64_t>(pointCount) * 6 +
                             static_cast<std::uint64_t>(surfaceCount) * 4;
    if (fixedArrays > body.remaining()) {
        error = "DTS group arrays exceed the remaining object body.";
        return false;
    }
    geometry.vertexIndices.reserve(indexCount);
    for (std::uint16_t index = 0; index < indexCount; ++index) {
        std::uint16_t pointIndex = 0;
        if (!body.readU16LE(pointIndex, error)) {
            return false;
        }
        if (pointIndex >= pointCount) {
            error = "DTS group index references a point outside its group.";
            return false;
        }
        geometry.vertexIndices.push_back(pointIndex);
    }

    geometry.rawPointCoordinates.reserve(pointCount);
    for (std::uint16_t index = 0; index < pointCount; ++index) {
        std::array<std::int16_t, 3> point{};
        for (auto& coordinate : point) {
            if (!readI16(body, coordinate, error)) {
                return false;
            }
        }
        geometry.rawPointCoordinates.push_back(point);
    }
    geometry.surfaces.reserve(surfaceCount);
    for (std::uint16_t index = 0; index < surfaceCount; ++index) {
        std::array<std::byte, 4> surface{};
        std::span<const std::byte> bytes;
        if (!body.readBytes(surface.size(), bytes, error)) {
            return false;
        }
        std::copy(bytes.begin(), bytes.end(), surface.begin());
        geometry.surfaces.push_back(surface);
    }

    context.summary.pointCount += pointCount;
    context.summary.vertexIndexCount += indexCount;
    for (std::uint16_t index = 0; index < polygonCount; ++index) {
        if (!parseObject(body, context, depth + 1, true, pointCount, indexCount,
                         surfaceCount, &geometry, error)) {
            error = "DTS polygon " + std::to_string(index) + ": " + error;
            return false;
        }
    }
    return true;
}

bool parsePartBody(
    std::uint32_t tag,
    BinaryReader& body,
    ParseContext& context,
    std::size_t depth,
    std::string& error
) {
    ++context.summary.partObjectCount;
    if (tag == TSGroupTag) {
        DtsGroupGeometry geometry;
        if (!parseGroupBody(body, context, depth, geometry, error)) {
            return false;
        }
        context.summary.groups.push_back(std::move(geometry));
        return true;
    }
    if (tag == TSPartListTag || tag == TSCellAnimPartTag ||
        tag == TSDetailPartTag || tag == TSBSPPartTag) {
        if (!readPartPrefix(body, error)) {
            return false;
        }
        std::uint16_t childCount = 0;
        if (!parsePartListTail(body, context, depth, childCount, error)) {
            return false;
        }
        if (tag == TSCellAnimPartTag) {
            return body.skip(2, error) && body.remaining() == 0;
        }
        if (tag == TSDetailPartTag) {
            return body.skip(static_cast<std::uint64_t>(childCount) * 2, error) &&
                   body.remaining() == 0;
        }
        if (tag == TSBSPPartTag) {
            std::uint16_t nodeCount = 0;
            if (!body.readU16LE(nodeCount, error)) {
                return false;
            }
            const auto nodeBytes = static_cast<std::uint64_t>(nodeCount) * 14;
            const auto auxiliaryBytes = static_cast<std::uint64_t>(nodeCount) * 2;
            if (nodeBytes + auxiliaryBytes > body.remaining()) {
                error = "DTS BSP part node arrays exceed the remaining object body.";
                return false;
            }
            DtsBspPart bspPart;
            bspPart.nodes.reserve(nodeCount);
            for (std::uint16_t index = 0; index < nodeCount; ++index) {
                std::array<std::byte, 14> node{};
                std::span<const std::byte> bytes;
                if (!body.readBytes(node.size(), bytes, error)) {
                    return false;
                }
                std::copy(bytes.begin(), bytes.end(), node.begin());
                bspPart.nodes.push_back(node);
            }
            bspPart.auxiliaryWords.reserve(nodeCount);
            for (std::uint16_t index = 0; index < nodeCount; ++index) {
                std::uint16_t word = 0;
                if (!body.readU16LE(word, error)) {
                    return false;
                }
                bspPart.auxiliaryWords.push_back(word);
            }
            if (body.remaining() != 0) {
                error = "DTS BSP part body contains unparsed bytes.";
                return false;
            }
            context.summary.bspParts.push_back(std::move(bspPart));
            return true;
        }
        return body.remaining() == 0;
    }
    if (tag == TSBitmapPartTag) {
        return readPartPrefix(body, error) &&
               body.skip(4, error) &&
               body.remaining() == 0;
    }
    error = "DTS part uses an unsupported class tag.";
    return false;
}

bool parseObject(
    BinaryReader& reader,
    ParseContext& context,
    std::size_t depth,
    bool polygon,
    std::uint16_t pointCount,
    std::uint16_t indexCount,
    std::uint16_t surfaceCount,
    DtsGroupGeometry* geometry,
    std::string& error
) {
    if (depth > MaximumNestingDepth) {
        error = "DTS object nesting exceeds the supported depth.";
        return false;
    }
    if (++context.objectsRead > MaximumNestedObjects) {
        error = "DTS shape exceeds the supported nested object count.";
        return false;
    }
    if (reader.remaining() < 8) {
        error = "DTS nested object header is truncated.";
        return false;
    }

    std::uint32_t tag = 0;
    std::uint32_t bodySize = 0;
    if (!reader.readU32LE(tag, error) || !reader.readU32LE(bodySize, error)) {
        return false;
    }
    const auto alignedSize = static_cast<std::uint64_t>(bodySize) + (bodySize & 1U);
    if (alignedSize > reader.remaining()) {
        error = "DTS nested object exceeds its parent body.";
        return false;
    }

    std::span<const std::byte> bodyBytes;
    if (!reader.readBytes(bodySize, bodyBytes, error)) {
        return false;
    }
    if ((bodySize & 1U) != 0) {
        if (!reader.skip(1, error)) {
            return false;
        }
    }

    BinaryReader body(bodyBytes);
    if (polygon) {
        if (tag != TSPolyTag && tag != TSSolidPolyTag &&
            tag != TSShadePolyTag && tag != TSGouraudPolyTag &&
            tag != TSTexture4PolyTag) {
            error = "DTS group contains an unsupported polygon class tag.";
            return false;
        }
        if (geometry == nullptr) {
            error = "DTS polygon has no owning group geometry.";
            return false;
        }
        DtsPolygon parsedPolygon;
        if (!parsePolygonBody(tag, body, pointCount, indexCount, surfaceCount,
                              parsedPolygon, error)) {
            return false;
        }
        geometry->polygons.push_back(parsedPolygon);
        ++context.summary.polygonCount;
        return true;
    }
    if (!parsePartBody(tag, body, context, depth, error)) {
        if (error.empty()) {
            error = "DTS part body does not match its declared layout.";
        }
        return false;
    }
    if (body.remaining() != 0) {
        error = "DTS nested object body contains unparsed bytes.";
        return false;
    }
    return true;
}

} // namespace

DtsShapeResult DtsShape::parseBody(
    std::span<const std::byte> bytes,
    bool includesAnimationList
) {
    BinaryReader body(bytes);
    ParseContext context;
    std::string error;
    if (!readPartPrefix(body, error)) {
        return {std::nullopt, "DTS TSShape body is shorter than its part prefix."};
    }
    std::uint16_t partCount = 0;
    if (!parsePartListTail(body, context, 0, partCount, error)) {
        return {std::nullopt, std::move(error)};
    }
    (void)partCount;

    std::uint16_t transformCount = 0;
    std::uint16_t sequenceCount = 0;
    if (!body.readU16LE(transformCount, error) ||
        !body.readU16LE(sequenceCount, error)) {
        return {std::nullopt, "DTS TSShape body is truncated before its transform counts."};
    }
    const auto sequenceBytes = static_cast<std::uint64_t>(sequenceCount) * 2;
    const auto transformBytes = static_cast<std::uint64_t>(transformCount) * 32;
    const auto shapeArraysSize = sequenceBytes + transformBytes;
    if (shapeArraysSize > body.remaining()) {
        return {std::nullopt, "DTS TSShape sequence or transform arrays do not fit the body."};
    }
    context.summary.sequenceLengthWords.reserve(sequenceCount);
    for (std::uint16_t index = 0; index < sequenceCount; ++index) {
        std::uint16_t word = 0;
        if (!body.readU16LE(word, error)) {
            return {std::nullopt, "DTS TSShape sequence-length array is truncated."};
        }
        context.summary.sequenceLengthWords.push_back(word);
    }
    context.summary.transformRecords.reserve(transformCount);
    for (std::uint16_t index = 0; index < transformCount; ++index) {
        std::array<std::byte, 32> transform{};
        std::span<const std::byte> bytes;
        if (!body.readBytes(transform.size(), bytes, error)) {
            return {std::nullopt, "DTS TSShape transform array is truncated."};
        }
        std::copy(bytes.begin(), bytes.end(), transform.begin());
        context.summary.transformRecords.push_back(transform);
    }

    if (!includesAnimationList) {
        if (body.remaining() != 0) {
            return {std::nullopt, "DTS TSShape body has unparsed bytes."};
        }
        return {context.summary, {}};
    }

    std::uint32_t animationTag = 0;
    std::uint32_t animationBodySize = 0;
    if (!body.readU32LE(animationTag, error) ||
        !body.readU32LE(animationBodySize, error)) {
        return {std::nullopt, "DTS ANShape is missing its ANAnimList header."};
    }
    if (animationTag != ANAnimListTag) {
        return {std::nullopt, "DTS ANShape has an unsupported animation-list tag."};
    }
    if (animationBodySize > body.remaining()) {
        return {std::nullopt, "DTS ANAnimList length does not match the ANShape body."};
    }
    std::span<const std::byte> animationBody;
    if (!body.readBytes(animationBodySize, animationBody, error)) {
        return {std::nullopt, "DTS ANAnimList body is truncated."};
    }
    if ((animationBodySize & 1U) != 0 && !body.skip(1, error)) {
        return {std::nullopt, "DTS ANAnimList alignment byte is missing."};
    }
    if (body.remaining() != 0) {
        return {std::nullopt, "DTS ANAnimList length does not match the ANShape body."};
    }
    auto animationResult = DtsAnimationParser::parse(animationBody);
    if (!animationResult) {
        return {std::nullopt, std::move(animationResult.error)};
    }
    context.summary.animation = std::move(animationResult.animation);
    return {context.summary, {}};
}

} // namespace es2
