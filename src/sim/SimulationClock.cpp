#include "sim/SimulationClock.hpp"

#include <algorithm>
#include <cmath>

namespace es2 {

SimulationClock::SimulationClock() noexcept
    : previous_(Clock::now()) {}

SimulationClock::SimulationClock(TimePoint start) noexcept
    : previous_(start) {}

SimulationClock::Delta SimulationClock::advance() noexcept {
    return advanceAt(Clock::now());
}

SimulationClock::Delta SimulationClock::advanceAt(TimePoint now) noexcept {
    if (now <= previous_) {
        return Delta::zero();
    }

    const auto elapsed = now - previous_;
    previous_ = now;
    return std::chrono::duration_cast<Delta>(elapsed);
}

void SimulationClock::reset() noexcept {
    previous_ = Clock::now();
}

void SimulationClock::reset(TimePoint now) noexcept {
    previous_ = now;
}

std::optional<FixedStepResult> FixedStepAccumulator::advance(Delta elapsed) noexcept {
    if (!std::isfinite(elapsed.count()) || elapsed < Delta::zero() ||
        elapsed.count() > Delta::max().count() - accumulated_.count()) {
        return std::nullopt;
    }

    accumulated_ += elapsed;
    const auto step = fixedStep();
    const auto dueTicks = std::floor(accumulated_.count() / step.count());
    const auto tickCount = static_cast<std::uint32_t>(
        std::min(dueTicks, static_cast<double>(MaximumCatchUpTicks)));
    Delta droppedTime = Delta::zero();
    if (dueTicks > static_cast<double>(MaximumCatchUpTicks)) {
        const auto remainder = std::fmod(accumulated_.count(), step.count());
        droppedTime = accumulated_ - step * MaximumCatchUpTicks - Delta{remainder};
        accumulated_ = Delta{remainder};
    } else {
        accumulated_ -= step * tickCount;
    }

    return FixedStepResult{
        tickCount,
        interpolationAlpha(),
        droppedTime
    };
}

void FixedStepAccumulator::reset() noexcept {
    accumulated_ = Delta::zero();
}

double FixedStepAccumulator::interpolationAlpha() const noexcept {
    return accumulated_.count() / fixedStep().count();
}

} // namespace es2
