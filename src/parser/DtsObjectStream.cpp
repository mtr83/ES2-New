#include "parser/DtsObjectStream.hpp"

#include "core/BinaryReader.hpp"

#include <string>
#include <utility>

namespace es2 {

DtsObjectStreamResult DtsObjectStream::parse(std::span<const std::byte> bytes) {
    if (bytes.empty()) {
        return {std::nullopt, "DTS object stream is empty."};
    }

    BinaryReader reader(bytes);
    std::vector<DtsObjectRecord> objects;
    while (reader.remaining() != 0) {
        if (objects.size() == MaximumRootObjectCount) {
            return {std::nullopt, "DTS object stream exceeds the supported root count."};
        }
        if (reader.remaining() < 8) {
            return {std::nullopt, "DTS object stream ends inside an object header."};
        }

        const auto headerOffset = static_cast<std::size_t>(reader.position());
        std::uint32_t classTag = 0;
        std::uint32_t bodySize = 0;
        std::string error;
        if (!reader.readU32LE(classTag, error) ||
            !reader.readU32LE(bodySize, error)) {
            return {std::nullopt, std::move(error)};
        }

        DtsRootKind kind;
        if (classTag == 0x00140008) {
            kind = DtsRootKind::TsShape;
        } else if (classTag == 0x001e0003) {
            kind = DtsRootKind::AnShape;
        } else {
            return {std::nullopt, "DTS stream contains an unsupported root class tag."};
        }
        if (bodySize > reader.remaining()) {
            return {std::nullopt, "DTS object body exceeds the remaining stream."};
        }

        const auto bodyOffset = static_cast<std::size_t>(reader.position());
        if (!reader.skip(bodySize, error)) {
            return {std::nullopt, std::move(error)};
        }
        if ((reader.position() & 1U) != 0) {
            if (!reader.skip(1, error)) {
                return {std::nullopt, "DTS object alignment byte is missing."};
            }
        }

        objects.push_back({classTag, bodySize, headerOffset, bodyOffset, kind});
    }

    return {std::move(objects), {}};
}

} // namespace es2
