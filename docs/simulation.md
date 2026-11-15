# Simulation timing

`ModernClockLoop` receives SDL performance-counter samples from the application
and schedules fixed 1/30-second updates independently of render cadence. The
loop validates the counter frequency and simulation rate, caps catch-up at five
steps per rendered frame, reports discarded elapsed time, and retains the
fractional remainder as an interpolation alpha. Counter-based inputs keep the
clock independently testable without SDL.

`ArenaSimulation::tick` consumes a positive `dtSeconds`; movement and turning
are expressed in meters, meters per second, and radians per second. Weapon and
contact cooldowns are remaining seconds rather than tick counts. These values
belong to an invented prototype arena and are not recovered EarthSiege 2
mechanics or asset coordinate scales.

The simulation keeps the authoritative current state and a previous snapshot.
The renderer receives an interpolated copy of actor and projectile positions
and shortest-path actor angles; interpolation never feeds back into simulation
updates. Projectile identifiers preserve correspondence when the live
projectile list changes between ticks.

Generated tests cover counter boundaries, irregular frame schedules,
catch-up/drop behavior, invalid inputs, equal simulation results at multiple
render rates, cooldown behavior, interpolation boundaries, and angle wrap.
The current SDL prototype still is not the original HERC, weapon, terrain,
campaign, or AI simulation. A fixed cadence is a foundation, not a claim that
the full game's simulation has been rebuilt.
