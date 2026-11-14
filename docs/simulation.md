# Simulation timing

`SimulationClock` measures frame elapsed time using C++'s monotonic
`std::chrono::steady_clock`. `FixedStepAccumulator` consumes that duration and
produces fixed 1/30-second simulation ticks, independent of render cadence. It
reports an interpolation fraction for rendering between the previous and
current completed tick states; rendering must not use that fraction to
extrapolate beyond the latest tick.

Catch-up is capped at five ticks per rendered frame. If more work is due, the
accumulator drops the excess whole ticks, preserves the fractional remainder,
and reports the dropped duration; the application logs that condition rather
than hiding it. This prevents a long pause from causing an unbounded update
spiral. Invalid or negative elapsed durations are rejected without changing
the accumulator.

The current SDL prototype advances a small arena encounter on fixed ticks.
Player turning and movement, a pursuing target, cooldown-based firing,
projectile collision, contact damage, and victory/defeat are implemented and
covered by core tests. All actor speeds, health values, arena bounds, and
cooldowns are invented placeholders; they are not evidence of recovered
EarthSiege 2 mechanics. This is not yet the original HERC, weapon, terrain,
campaign, or AI simulation. Fixed cadence is a foundation, not a claim that the
full game's simulation has been rebuilt.
