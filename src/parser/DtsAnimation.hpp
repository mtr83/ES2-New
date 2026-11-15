#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace es2 {

struct DtsAnimationFrame {
    std::uint16_t tick = 0;
    std::uint16_t firstTransition = 0;
    std::uint16_t transitionCount = 0;
};

struct DtsAnimationSequence {
    bool cyclic = false;
    std::uint16_t tick = 0;
    std::uint16_t priority = 0;
    std::uint16_t groundMovement = 0;
    std::vector<DtsAnimationFrame> frames;
    std::vector<std::int16_t> partSlots;
    std::vector<std::int16_t> poseIndices;
};

struct DtsAnimationTransition {
    std::uint16_t tick = 0;
    std::uint16_t destinationSequence = 0;
    std::uint16_t destinationFrame = 0;
    std::uint16_t groundMovement = 0;
};

struct DtsAnimationPose {
    std::array<std::uint16_t, 3> rawRotationWords{};
    std::array<std::int16_t, 3> rawTranslationWords{};
};

struct DtsAnimationRelation {
    std::int16_t parentSlot = -1;
    std::int16_t destinationSlot = 0;
};

struct DtsAnimation {
    std::vector<DtsAnimationSequence> sequences;
    std::vector<DtsAnimationTransition> transitions;
    std::vector<DtsAnimationPose> poses;
    std::vector<std::int16_t> defaultPoseIndices;
    std::vector<DtsAnimationRelation> relations;
};

struct DtsAnimationResult;

class DtsAnimationParser {
public:
    static DtsAnimationResult parse(std::span<const std::byte> body);
};

struct DtsAnimationResult {
    std::optional<DtsAnimation> animation;
    std::string error;

    explicit operator bool() const noexcept {
        return animation.has_value();
    }
};

} // namespace es2
