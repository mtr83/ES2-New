# Game state transitions

`GameStateManager` owns the current in-process state, initially `Shell`, and
supports immediate transitions between `Shell` and `Simulation`. It has no
SDL, renderer, or process-launch dependency. Unknown enum values are rejected
without changing the current state; requesting the current state again is
valid and leaves it unchanged.

The manager only tracks which state is active. State-specific resources,
entry/exit hooks, campaign/save ownership, and user-facing navigation are not
implemented yet.

The current engine configuration persistence (`asset_root` in
`es2_config.toml`) is separate from campaign saves. The project has no `.SAV`
reader, writer, or save-slot model; the packaged `SAV/GAMEFILE.STR` index is
not interpreted. Save compatibility is unverified and is part of the full
rebuild's completion criteria, not a feature that can be silently omitted.

The SDL prototype displays the original runtime-loaded Hangar bitmap with a
keyboard menu. Enter selects its Simulation prototype, Escape returns to the
shell, and Escape from the shell exits. Simulation currently includes an
invented arena encounter (movement, firing, one pursuing target, damage, and
win/lose states) alongside a terrain-texture placeholder and raw DTS geometry
preview. These mechanics are not recovered EarthSiege 2 gameplay, and this
transition does not yet provide campaign missions or the final mission
renderer. See [simulation.md](./simulation.md) and [rendering.md](./rendering.md).

The command policy lives in the core manager and is tested without SDL:
Confirm enters simulation only from the shell, Back returns to the shell from
simulation or requests exit from the shell, and None is ignored.
