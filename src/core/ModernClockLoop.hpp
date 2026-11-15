#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <stdexcept>

namespace es2 {

struct ModernClockUpdate {
    std::uint32_t stepCount = 0;
    double interpolationAlpha = 0.0;
    double droppedTimeSeconds = 0.0;
};

class ModernClockLoop {
public:
    static constexpr double DefaultSimulationHz = 30.0;
    static constexpr std::uint32_t DefaultMaximumCatchUpSteps = 5;

    ModernClockLoop(
        std::uint64_t counterFrequency,
        std::uint64_t initialCounter,
        double simulationHz = DefaultSimulationHz,
        std::uint32_t maximumCatchUpSteps = DefaultMaximumCatchUpSteps
    )
        : counterFrequency_(counterFrequency),
          lastCounter_(initialCounter),
          fixedDeltaSeconds_(validatedFixedDelta(simulationHz)),
          maximumCatchUpSteps_(maximumCatchUpSteps) {
        if (counterFrequency_ == 0) {
            throw std::invalid_argument("Performance-counter frequency must be non-zero.");
        }
        if (maximumCatchUpSteps_ == 0) {
            throw std::invalid_argument("Maximum catch-up steps must be non-zero.");
        }
    }

    [[nodiscard]] ModernClockUpdate advanceAt(std::uint64_t counter) noexcept {
        double elapsedSeconds = 0.0;
        if (counter >= lastCounter_) {
            elapsedSeconds =
                static_cast<double>(counter - lastCounter_) /
                static_cast<double>(counterFrequency_);
        }
        lastCounter_ = counter;
        accumulatedSeconds_ += elapsedSeconds;

        const auto dueSteps = std::floor(accumulatedSeconds_ / fixedDeltaSeconds_);
        const auto stepCount = static_cast<std::uint32_t>(
            std::min(dueSteps, static_cast<double>(maximumCatchUpSteps_)));
        double droppedTimeSeconds = 0.0;
        if (dueSteps > static_cast<double>(maximumCatchUpSteps_)) {
            const auto remainder = std::fmod(accumulatedSeconds_, fixedDeltaSeconds_);
            droppedTimeSeconds =
                accumulatedSeconds_ -
                fixedDeltaSeconds_ * static_cast<double>(stepCount) -
                remainder;
            accumulatedSeconds_ = remainder;
        } else {
            accumulatedSeconds_ -= fixedDeltaSeconds_ * static_cast<double>(stepCount);
        }

        totalSteps_ += stepCount;
        const auto interpolationAlpha = std::clamp(
            accumulatedSeconds_ / fixedDeltaSeconds_,
            0.0,
            std::nextafter(1.0, 0.0));
        return {
            stepCount,
            interpolationAlpha,
            droppedTimeSeconds
        };
    }

    void reset(std::uint64_t counter) noexcept {
        lastCounter_ = counter;
        accumulatedSeconds_ = 0.0;
    }

    [[nodiscard]] double fixedDeltaSeconds() const noexcept {
        return fixedDeltaSeconds_;
    }

    [[nodiscard]] std::uint64_t totalSteps() const noexcept {
        return totalSteps_;
    }

    [[nodiscard]] static float interpolateAngleRadians(
        float fromRadians,
        float toRadians,
        float alpha
    ) noexcept {
        const auto difference = std::atan2(
            std::sin(toRadians - fromRadians),
            std::cos(toRadians - fromRadians));
        return fromRadians + difference * alpha;
    }

    [[nodiscard]] static constexpr float interpolateScalar(
        float fromValue,
        float toValue,
        float alpha
    ) noexcept {
        return fromValue + (toValue - fromValue) * alpha;
    }

private:
    static double validatedFixedDelta(double simulationHz) {
        if (!std::isfinite(simulationHz) || simulationHz <= 0.0) {
            throw std::invalid_argument("Simulation rate must be finite and positive.");
        }
        const auto fixedDelta = 1.0 / simulationHz;
        if (!std::isfinite(fixedDelta) || fixedDelta <= 0.0) {
            throw std::invalid_argument("Simulation rate produces an invalid fixed step.");
        }
        return fixedDelta;
    }

    std::uint64_t counterFrequency_;
    std::uint64_t lastCounter_;
    double fixedDeltaSeconds_;
    std::uint32_t maximumCatchUpSteps_;
    double accumulatedSeconds_ = 0.0;
    std::uint64_t totalSteps_ = 0;
};

} // namespace es2
