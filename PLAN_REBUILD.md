# ES2 Clean-Room Rebuild Audit and Refactoring Plan

## Scope and status

This plan audits the current `src/`, `CMakeLists.txt`, and `PLAN.md` against
the clean-room and modern-engineering requirements in `.ai_skill/SKILL.md`.
It does not claim that the current prototype is a complete game, and it does
not infer scales or animation encodings that have not been established by
format evidence.

The requested templates were copied where destinations were absent:

- `src/core/ModernClockLoop.hpp` — copied from
  `.ai_skill/templates/ModernClockLoop.hpp`.
- `src/core/VfsLegalGate.hpp` — copied from
  `.ai_skill/templates/VfsLegalGate.hpp`.
- `CMakePresets.json` — copied from
  `.ai_skill/templates/CMakePresets.base.json`.
- `src/core/BinaryReader.hpp` already exists and is used by the parsers. It
  was left intact rather than replaced with the differently namespaced
  template.

The copied clock and gate templates have since been adapted to the `es2`
namespace and integrated: the gate verifies the prototype's required VFS
members before SDL startup, and the clock drives the fixed-step simulation.

## Audit findings

### Section 1 — Legal clean-room

**Compliant or partially compliant**

- `ES2/` and build directories are ignored. The source tree parses user-owned
  files through the VOL VFS; no retail payloads are compiled into C++ arrays
  or included as CMake sources.
- The application accepts `--data-path` (`--assets` remains an alias), checks
  for `DATA/` and `VOL/`, mounts the discovered archives, and verifies the
  prototype's required shell/simulation bitmap and palette members through
  the VFS before SDL initialization.

**Gaps**

- The startup gate now checks the four assets required by the current
  prototype. Its manifest must grow with later shell, campaign, mission,
  audio, and video features; do not describe this limited check as full-game
  asset validation.
- `--data-path` has precedence over saved configuration; defaults then try
  `./orig_data` and executable-relative candidates. Invalid candidates are
  reported, and a bad explicit path fails without silently selecting another
  installation.
- Retail extensions/directories are ignored, and `.githooks/pre-commit`
  rejects staged retail files. This worktree activates it through
  `core.hooksPath=.githooks`; fresh clones must configure that setting.
- The knowledge-base manifest names original executables as well as data
  files. Confirm which runtime data are actually required; do not make the
  clean-room engine launch or copy original executables merely to satisfy a
  manifest.

### Section 2 — Modern engineering translation

**Binary parsing and casts**

- `src/core/BinaryReader.hpp/.cpp` uses bounded `std::span<const std::byte>`
  reads and explicit little-endian decoding. DTS, DBM, DPL, and MFORMS parsers
  read fields individually; no packed-structure deserialization or raw
  binary-structure pointer casts were found.
- The `reinterpret_cast`s in `src/core/VolArchive.cpp` adapt byte buffers to
  `char` for stream/string APIs; `memcpy` copies payload bytes. Neither is a
  cast of binary data to a C++ structure.
- No fixed-point arithmetic or BAM-to-radian conversion was found in `src/`.
  DTS geometry points, animation pose rotations/translations, and MFORMS pairs
  are explicitly named raw words. The preview casts raw DTS points to `float`
  only for a diagnostic projection, not a verified asset scale or model
  transform. Their fixed-point/BAM status and units must be established before
  converting them.
- `BinaryReader` does not currently expose signed 16-bit, fixed-coordinate,
  BAM, or SI conversion helpers. Existing parser-local signed reads should be
  consolidated only after each field's encoding is supported by evidence.

**Numeric field map established so far**

- `TSGroup` points follow a 12-byte prefix, four 16-bit counts, and
  `indexCount × 2` bytes of indices. Each point is three signed little-endian
  words at a 6-byte stride. Axis order, scale, and units remain unknown.
- Each `ANAnimList` pose is 12 bytes: three unsigned 16-bit rotation words at
  relative offsets 0/2/4, followed by three signed 16-bit translation words
  at 6/8/10. No BAM, axis/order, or fractional-bit conversion is established.
- TSShape transform records are 32 opaque bytes; the surveyed corpus has zero
  such records. Sequence/frame/transition words are structurally ticks, but
  their frequency and playback semantics are unknown.
- MFORMS records start at byte 2 and have a 28-byte stride; each of seven
  pairs occupies four bytes and contains two signed 16-bit words. One traced
  consumer uses three adjacent signed words as a position delta and applies a
  basis calculation with a right shift of 14. That shift does not establish
  MFORMS fractional bits or world units.
- The DBSIM class registry maps serialized tags directly to named callbacks:
  TSShape `0x00140008` → `0x00490c5c`, ANSequence `0x001e0001` →
  `0x004912e4`, ANAnimList `0x001e0002` → `0x00491944`, ANShape
  `0x001e0003` → `0x00492058`, and ANCyclicSequence `0x001e0004` →
  `0x00491894`. `0x0048e398` is TSGouraudPoly (`0x00140009`), not TSShape.
  Their callbacks write vtables into bounded scratch-arena slices; the asset
  input stream is separate. TSShape and ANShape share reader `0x00490d5c`,
  while ANSequence/ANCyclicSequence share `0x004913e4`; ANAnimList uses
  `0x00491aa4`. No pose-scale, transform, or tick conversion is established.
- Do not convert these fields until asset-format evidence and consumer
  behavior jointly establish scale, axes, and units.

**Clock, timers, and interpolation**

- `ModernClockLoop` is now driven by SDL performance-counter samples, validates
  its frequency and simulation rate, caps updates at five per frame, reports
  discarded time, and exposes a fractional interpolation alpha.
- `ArenaSimulation::tick(input, dtSeconds)` now uses explicit SI-named
  prototype coordinates/speeds and seconds-based cooldowns. The chosen values
  are still invented; they do not establish the units or scale of original
  DTS/MFORMS data.
- The arena keeps a prior snapshot and returns render-only interpolated
  positions and shortest-path angles. Simulation updates continue to use the
  authoritative current state; projectiles are matched by stable IDs.
- The `tick` fields in `DtsAnimation` describe parsed asset records; they are
  not runtime cooldown timers and must not be changed without format-level
  timing evidence.

**Build and current plan**

- `CMakeLists.txt` already declares CMake 3.25, C++20, SDL3, core tests, and
  compiler warnings. It currently builds an SDL_Renderer prototype; it does
  not yet provide the Vulkan/Metal GPU path or cross-platform validation
  described by the broader rebuild target.
- The starter `CMakePresets.json` is now present. Its configure presets and
  platform toolchains still need validation on their respective systems.
  `cmake --list-presets` succeeds on this Linux host and lists four presets;
  the iPadOS/Xcode preset is omitted here because Xcode is unavailable on
  Linux and must be checked on its target host. The Linux preset has now
  configured, built, and passed CTest.
- `PLAN.md` accurately labels the current build as a prototype and records
  substantial format unknowns. It does not yet give an ordered implementation
  plan for the legal gate, SI conversions, timer conversion, or state
  interpolation; this file supplies those steps.

## Exact refactoring steps

1. **Make the legal boundary enforceable.**
   - **Implemented for the prototype's current runtime assets:** retail path
     quarantine, active staged-file hook, pre-SDL VOL verification, explicit
     path/config/default candidate precedence, and generated gate tests.
   - Before calling this complete for the full game, extend the required-file
     manifest when additional runtime features are implemented. Keep retail
     bytes out of tests and version control.

2. **Adopt a validated elapsed-time loop.**
   - **Implemented for the prototype:** the SDL performance counter now drives
     the single fixed-step loop; the old chrono clock/accumulator was removed.
     Frequency/rate validation, five-step catch-up, dropped-time reporting,
     seconds-based updates/cooldowns, and render-only snapshot interpolation
     are covered by generated tests across multiple render schedules.
   - Keep original-game coordinate scales and timing encodings unresolved
     until format/callsite evidence establishes them; do not transfer the
     prototype's SI choices to parsed retail fields by assumption.

3. **Translate encoded numeric fields at parser boundaries.**
   - Initial layouts and offsets are recorded in `docs/formats/dts.md`,
     `docs/formats/mforms.md`, and above. Continue tracing consumers for
     point, rotation, translation, and transform scale, axis/order, and unit
     evidence; leave unknowns raw.
   - Extend the existing bounded `BinaryReader` API with checked signed reads
     and conversion helpers only for proven fixed-point and BAM fields.
     Validate fractional-bit ranges and use explicit float/radian conversions.
   - Convert each proven field once while parsing into typed float/radian
     engine structures. Avoid converting raw indices, timestamps, or
     unresolved integer fields by guesswork.
   - Introduce the agreed float math types (`glm::vec3`, `glm::mat4`,
     `glm::quat`) and establish hierarchy/transform tests before replacing
     the raw diagnostic DTS preview.
   - Add generated byte fixtures that verify exact converted values,
     signedness, bounds failures, and that unsupported encodings fail
     explicitly.

4. **Validate the copied build presets and acceptance gates.**
   - `cmake --list-presets` and the Linux preset configure/build/test now pass.
     Validate macOS, Windows, and iPadOS presets on matching toolchains before
     marking those platforms supported.
   - Keep CMake target dependencies explicit; add SDL_GPU/Vulkan/Metal
     selection only after backend availability and runtime behavior are
     tested.
   - Update `PLAN.md` as each step is verified; keep parser, timing, legal
     boundary, and runtime game acceptance statuses distinct.

## Validation performed for this audit

- Confirmed the three absent template destinations were copied byte-for-byte;
  the pre-existing `src/core/BinaryReader.hpp` was not overwritten.
- `cmake --list-presets` parsed the copied JSON successfully and listed the
  four presets available on this Linux host. The Linux preset configured,
  built, and passed CTest; the Xcode/iPadOS preset requires validation on
  macOS.
- The initial audit found tick-count cooldowns; these are now seconds-based.
  The byte-buffer casts remain ordinary stream/string adapters, and no
  packed-structure deserialization was found.
- The legal gate is implemented in `src/core/VfsLegalGate.*` and uses VFS
  metadata to verify nested members without extracting retail assets. The
  project builds and all core tests pass. A generated staged `.DTS` probe was
  rejected by the active hook and removed after the check.
- `ModernClockLoop` and the interpolated arena update path build and pass the
  generated clock, cadence, cooldown, and interpolation tests.
