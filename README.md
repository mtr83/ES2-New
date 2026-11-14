# EarthSiege 2 Rebuild

This is a clean-room C++20 engine prototype. Its source and executable contain
no original game code or assets. The extracted installation already present in
`ES2/` is separate runtime data, ignored by Git, and is not added to CMake
targets. Original files are selected by the user and read from their existing
location at runtime.

## Requirements

- CMake 3.25 or newer
- A C++20 compiler
- SDL3 development files with a CMake package configuration

## Configure, build, and test

With SDL3 development files installed:

```sh
cmake -S . -B build
cmake --build build
ctest --test-dir build --output-on-failure
```

The core tests can be built without SDL3 development files:

```sh
cmake -S . -B build-core -DES2_BUILD_APP=OFF
cmake --build build-core
ctest --test-dir build-core --output-on-failure
```

At startup the application validates and indexes the selected installation's
`.VOL` archives. The Simulation view currently combines a prototype arena
encounter with a terrain-texture placeholder and experimental wireframe preview
built from runtime DTS model geometry. Arena movement, firing, an approaching
target, collision damage, and win/lose states are implemented as a small
invented vertical slice. These are not recovered EarthSiege 2 mechanics, and
the application is not yet a playable rebuild of the original game.

The core exposes a read-only `VolArchive` and `VolFileSystem`. It supports the
stored (`2`) entry format observed in the supplied retail archives, performs
case-insensitive path lookup, and applies both program-mask filtering and
archive precedence when paths occur in multiple volumes. Callers must supply
the shell (`0x100`) or simulation (`0x1`) program mask for a lookup. Other
compression types are reported as unsupported rather than silently misread.
The VFS can also list paths under a case-insensitive directory prefix, applying
the same program-mask filtering and higher-precedence duplicate selection.

The core also has a bounded parser for the observed 256-color `.DPL` palette
variant. See [docs/formats/dpl.md](./docs/formats/dpl.md) for its supported
layout and unresolved fields.

The core also parses the observed fixed-width `MFORMS.DAT` table while keeping
the meaning and units of its signed coordinate pairs explicitly unresolved.
See [docs/formats/mforms.md](./docs/formats/mforms.md).

The core also parses the observed raw 8-bit `.DBM` bitmaps and `.DBA`/`.HBA`
arrays. Unsupported encodings and unexplained trailing bytes fail explicitly.
See [docs/formats/dbm.md](./docs/formats/dbm.md) for the format subset and the
known `CORNERS.DBA` length anomaly.

The core indexes top-level `TSShape` and `ANShape` objects in `.DTS` streams
and validates and retains the supported TSShape part/geometry structure.
It also decodes the bounded ANAnimList sequence/pose records while preserving
an observed frame-transition-range anomaly. See
[docs/formats/dts.md](./docs/formats/dts.md) for the supported subset and
limitations.

The simulation layer includes a monotonic frame clock and a tested fixed-step
accumulator that schedules simulation updates at 30 Hz, caps catch-up at five
ticks per rendered frame, reports dropped time, and exposes an interpolation
fraction. A simple prototype arena currently uses those ticks for movement,
firing, projectile hits, contact damage, and encounter outcomes. Its rules and
parameters are placeholders, not original game behavior. See
[docs/simulation.md](./docs/simulation.md).

The core also has a platform-independent [game-state manager](./docs/game-state.md)
that transitions between the shell and simulation states in-process. State
selection is wired to Enter/Escape in the SDL application, with the active
state shown in the window title. Original mission rendering, state-specific
resource ownership, campaign flow, and save handling are not implemented yet.

The SDL loop uses a centered 4:3 logical canvas. The Hangar view loads a
paletted bitmap and provides a keyboard menu: Up/Down selects the Simulation
prototype or Exit, Enter activates the selection, and Escape exits. The screen
labels the build as a prototype. In Simulation, use W/S to move, A/D to turn,
and Space to fire at the pursuing target; R restarts the arena. Use Left/Right
to browse DTS models, J/L to rotate the preview, T to toggle auto-rotation,
Plus/Equals and Minus to zoom, and 0 to reset zoom. The simulation panel also
loads one paletted texture record from the selected original installation and
shows a large, clipped normalized wireframe of parsed geometry.
The selected asset path and browsing hint appear in the view; the preview
remains clipped to its panel.
Hierarchy, transforms, materials, and game-space coordinates are not applied,
so this is a parser-to-renderer integration check rather than a faithful model
render; see [docs/rendering.md](./docs/rendering.md). The arena rules are
invented and do not establish original campaign, combat, or save compatibility.

## Select original assets

On first launch, provide either the original installation root or its `DATA`
directory:

```sh
./build/earth_siege_2 --assets /path/to/EarthSiege2
./build/earth_siege_2 --assets /path/to/EarthSiege2/DATA
```

The selected location must contain a `DATA/` directory and a sibling `VOL/`
directory with at least one `.VOL` archive. The validated installation root is
saved as `es2_config.toml` in SDL's per-user preference directory. To change
it, run the application again with `--assets`.

The executable never copies original assets into generated build outputs or
distributables.
