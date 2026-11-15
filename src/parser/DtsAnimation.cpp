#include "parser/DtsAnimation.hpp"

#include "core/BinaryReader.hpp"

#include <array>
#include <bit>
#include <cstdint>
#include <limits>
#include <string>
#include <utility>

namespace es2 {
namespace {

constexpr std::uint32_t ANSequenceTag = 0x001e0001;
constexpr std::uint32_t ANCyclicSequenceTag = 0x001e0004;
constexpr std::size_t MaximumSequenceCount = 4096;

bool readI16(BinaryReader& reader, std::int16_t& value, std::string& error) {
    std::uint16_t encoded = 0;
    if (!reader.readU16LE(encoded, error)) {
        return false;
    }
    value = std::bit_cast<std::int16_t>(encoded);
    return true;
}

bool parseSequence(
    BinaryReader& reader,
    DtsAnimationSequence& sequence,
    std::string& error
) {
    if (reader.remaining() < 8) {
        error = "DTS animation sequence body is shorter than its fixed header.";
        return false;
    }
    std::uint16_t frameCount = 0;
    if (!reader.readU16LE(sequence.tick, error) ||
        !reader.readU16LE(sequence.priority, error) ||
        !reader.readU16LE(sequence.groundMovement, error) ||
        !reader.readU16LE(frameCount, error)) {
        return false;
    }
    if (sequence.groundMovement > 1) {
        error = "DTS animation sequence has an unsupported ground-movement value.";
        return false;
    }
    if (static_cast<std::uint64_t>(frameCount) * 6 + 2 > reader.remaining()) {
        error = "DTS animation sequence frame records exceed its body.";
        return false;
    }

    sequence.frames.reserve(frameCount);
    for (std::uint16_t index = 0; index < frameCount; ++index) {
        DtsAnimationFrame frame;
        if (!reader.readU16LE(frame.tick, error) ||
            !reader.readU16LE(frame.firstTransition, error) ||
            !reader.readU16LE(frame.transitionCount, error)) {
            return false;
        }
        sequence.frames.push_back(frame);
    }

    std::uint16_t partCount = 0;
    if (!reader.readU16LE(partCount, error)) {
        error = "DTS animation sequence is missing its part-slot count.";
        return false;
    }
    const auto partSlotBytes = static_cast<std::uint64_t>(partCount) * 2;
    const auto poseIndexCount = static_cast<std::uint64_t>(frameCount) * partCount;
    const auto poseIndexBytes = poseIndexCount * 2;
    if (partSlotBytes + poseIndexBytes != reader.remaining()) {
        error = "DTS animation sequence part and pose arrays do not match its body size.";
        return false;
    }

    sequence.partSlots.reserve(partCount);
    for (std::uint16_t index = 0; index < partCount; ++index) {
        std::int16_t partSlot = 0;
        if (!readI16(reader, partSlot, error)) {
            return false;
        }
        sequence.partSlots.push_back(partSlot);
    }
    sequence.poseIndices.reserve(static_cast<std::size_t>(poseIndexCount));
    for (std::uint64_t index = 0; index < poseIndexCount; ++index) {
        std::int16_t poseIndex = 0;
        if (!readI16(reader, poseIndex, error)) {
            return false;
        }
        sequence.poseIndices.push_back(poseIndex);
    }
    return true;
}

bool readObject(
    BinaryReader& reader,
    std::uint32_t& tag,
    std::span<const std::byte>& body,
    std::string& error
) {
    std::uint32_t bodySize = 0;
    if (!reader.readU32LE(tag, error) || !reader.readU32LE(bodySize, error)) {
        return false;
    }
    if (tag != ANSequenceTag && tag != ANCyclicSequenceTag) {
        error = "DTS ANAnimList contains an unsupported sequence class tag.";
        return false;
    }

    const auto alignedSize = static_cast<std::uint64_t>(bodySize) + (bodySize & 1U);
    if (alignedSize > reader.remaining()) {
        error = "DTS animation sequence exceeds the ANAnimList body.";
        return false;
    }
    if (!reader.readBytes(bodySize, body, error)) {
        return false;
    }
    if ((bodySize & 1U) != 0 && !reader.skip(1, error)) {
        error = "DTS animation sequence alignment byte is missing.";
        return false;
    }
    return true;
}

bool readCount(
    BinaryReader& reader,
    std::uint16_t& count,
    std::uint64_t minimumBytesPerRecord,
    std::string_view field,
    std::string& error
) {
    if (!reader.readU16LE(count, error)) {
        return false;
    }
    if (minimumBytesPerRecord != 0 &&
        static_cast<std::uint64_t>(count) * minimumBytesPerRecord > reader.remaining()) {
        error = "DTS ANAnimList " + std::string(field) +
                " count exceeds its bounded body.";
        return false;
    }
    return true;
}

} // namespace

DtsAnimationResult DtsAnimationParser::parse(std::span<const std::byte> bytes) {
    BinaryReader reader(bytes);
    DtsAnimation animation;
    std::string error;

    std::uint16_t sequenceCount = 0;
    if (!readCount(reader, sequenceCount, 8, "sequence", error)) {
        return {std::nullopt, std::move(error)};
    }
    if (sequenceCount > MaximumSequenceCount) {
        return {std::nullopt, "DTS ANAnimList exceeds the supported sequence count."};
    }
    animation.sequences.reserve(sequenceCount);
    for (std::uint16_t index = 0; index < sequenceCount; ++index) {
        if (reader.remaining() < 8) {
            return {std::nullopt, "DTS ANAnimList sequence header is truncated."};
        }
        std::uint32_t tag = 0;
        std::span<const std::byte> sequenceBody;
        if (!readObject(reader, tag, sequenceBody, error)) {
            return {std::nullopt, std::move(error)};
        }
        BinaryReader sequenceReader(sequenceBody);
        DtsAnimationSequence sequence;
        sequence.cyclic = tag == ANCyclicSequenceTag;
        if (!parseSequence(sequenceReader, sequence, error)) {
            return {std::nullopt, "DTS animation sequence " +
                                     std::to_string(index) + ": " + error};
        }
        animation.sequences.push_back(std::move(sequence));
    }

    std::uint16_t transitionCount = 0;
    if (!readCount(reader, transitionCount, 8, "transition", error)) {
        return {std::nullopt, std::move(error)};
    }
    animation.transitions.reserve(transitionCount);
    for (std::uint16_t index = 0; index < transitionCount; ++index) {
        DtsAnimationTransition transition;
        if (!reader.readU16LE(transition.tick, error) ||
            !reader.readU16LE(transition.destinationSequence, error) ||
            !reader.readU16LE(transition.destinationFrame, error) ||
            !reader.readU16LE(transition.groundMovement, error)) {
            return {std::nullopt, std::move(error)};
        }
        if (transition.destinationSequence >= animation.sequences.size() ||
            transition.destinationFrame >=
                animation.sequences[transition.destinationSequence].frames.size()) {
            return {std::nullopt, "DTS animation transition has an invalid destination."};
        }
        animation.transitions.push_back(transition);
    }

    std::uint16_t poseCount = 0;
    if (!readCount(reader, poseCount, 12, "pose", error)) {
        return {std::nullopt, std::move(error)};
    }
    animation.poses.reserve(poseCount);
    for (std::uint16_t index = 0; index < poseCount; ++index) {
        DtsAnimationPose pose;
        for (auto& rotation : pose.rawRotationWords) {
            if (!reader.readU16LE(rotation, error)) {
                return {std::nullopt, std::move(error)};
            }
        }
        for (auto& translation : pose.rawTranslationWords) {
            if (!readI16(reader, translation, error)) {
                return {std::nullopt, std::move(error)};
            }
        }
        animation.poses.push_back(pose);
    }

    for (const auto& sequence : animation.sequences) {
        for (const auto poseIndex : sequence.poseIndices) {
            if (poseIndex < 0 ||
                static_cast<std::uint16_t>(poseIndex) >= animation.poses.size()) {
                return {std::nullopt, "DTS animation sequence references a pose outside the pool."};
            }
        }
    }

    std::uint16_t defaultCount = 0;
    if (!readCount(reader, defaultCount, 2, "default pose", error)) {
        return {std::nullopt, std::move(error)};
    }
    animation.defaultPoseIndices.reserve(defaultCount);
    for (std::uint16_t index = 0; index < defaultCount; ++index) {
        std::int16_t poseIndex = 0;
        if (!readI16(reader, poseIndex, error)) {
            return {std::nullopt, std::move(error)};
        }
        if (poseIndex < 0 || static_cast<std::uint16_t>(poseIndex) >= animation.poses.size()) {
            return {std::nullopt, "DTS default pose references a pose outside the pool."};
        }
        animation.defaultPoseIndices.push_back(poseIndex);
    }

    std::uint16_t relationCount = 0;
    if (!readCount(reader, relationCount, 4, "relation", error)) {
        return {std::nullopt, std::move(error)};
    }
    animation.relations.reserve(relationCount);
    std::array<bool, static_cast<std::size_t>(
                         std::numeric_limits<std::int16_t>::max()) + 1>
        seenDestinations{};
    for (std::uint16_t index = 0; index < relationCount; ++index) {
        DtsAnimationRelation relation;
        if (!readI16(reader, relation.parentSlot, error) ||
            !readI16(reader, relation.destinationSlot, error)) {
            return {std::nullopt, std::move(error)};
        }
        if (relation.parentSlot < -1 || relation.destinationSlot < 0) {
            return {std::nullopt, "DTS animation relation contains a negative transform slot."};
        }
        const auto destination = static_cast<std::size_t>(relation.destinationSlot);
        if (seenDestinations[destination]) {
            return {std::nullopt, "DTS animation relation has a duplicate destination slot."};
        }
        if (relation.parentSlot >= 0 &&
            !seenDestinations[static_cast<std::size_t>(relation.parentSlot)]) {
            return {std::nullopt, "DTS animation relation parent is not defined earlier."};
        }
        seenDestinations[destination] = true;
        animation.relations.push_back(relation);
    }

    if (reader.remaining() != 0) {
        return {std::nullopt, "DTS ANAnimList contains unparsed trailing bytes."};
    }
    return {std::move(animation), {}};
}

} // namespace es2
