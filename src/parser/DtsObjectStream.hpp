#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace es2 {

enum class DtsRootKind {
    TsShape,
    AnShape
};

struct DtsObjectRecord {
    std::uint32_t classTag = 0;
    std::uint32_t bodySize = 0;
    std::size_t headerOffset = 0;
    std::size_t bodyOffset = 0;
    DtsRootKind kind = DtsRootKind::TsShape;
};

struct DtsObjectStreamResult;

class DtsObjectStream {
public:
    static constexpr std::size_t MaximumRootObjectCount = 4096;

    static DtsObjectStreamResult parse(std::span<const std::byte> bytes);
};

struct DtsObjectStreamResult {
    std::optional<std::vector<DtsObjectRecord>> objects;
    std::string error;

    explicit operator bool() const noexcept {
        return objects.has_value();
    }
};

} // namespace es2
