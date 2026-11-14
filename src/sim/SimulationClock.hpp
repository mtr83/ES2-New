#pragma once

#include <chrono>
#include <cstdint>
#include <optional>

namespace es2 {

class SimulationClock {
public:
    using Clock = std::chrono::steady_clock;
    using TimePoint = Clock::time_point;
    using Delta = std::chrono::duration<double>;

    SimulationClock() noexcept;
    explicit SimulationClock(TimePoint start) noexcept;

    Delta advance() noexcept;
    Delta advanceAt(TimePoint now) noexcept;
    void reset() noexcept;
    void reset(TimePoint now) noexcept;

private:
    TimePoint previous_;
};

struct FixedStepResult {
    std::uint32_t tickCount = 0;
    double interpolationAlpha = 0.0;
    SimulationClock::Delta droppedTime = SimulationClock::Delta::zero();
};

class FixedStepAccumulator {
public:
    using Delta = SimulationClock::Delta;

    static constexpr std::uint32_t TicksPerSecond = 30;
    static constexpr std::uint32_t MaximumCatchUpTicks = 5;

    std::optional<FixedStepResult> advance(Delta elapsed) noexcept;
    void reset() noexcept;
    double interpolationAlpha() const noexcept;

    static constexpr Delta fixedStep() noexcept {
        return Delta{1.0 / TicksPerSecond};
    }

private:
    Delta accumulated_ = Delta::zero();
};

} // namespace es2
