# EarthSiege 2 Rebuild Plan

## Current status

The clean-room application foundation is in place: CMake/C++20, an SDL3
startup/window loop, user preference persistence, and runtime selection of an
original installation path. Startup now validates the runtime's required
shell and simulation resources through the read-only `.VOL` VFS before SDL
initialization. The VFS milestone is validated against all 11 supplied
archives. The current executable is an asset-loading prototype, not a playable
game. See
[FINDINGS.md](./FINDINGS.md) for verified details and remaining unknowns.

## Target outcome and completion criteria

The target is a usable, end-to-end clean-room rebuild of EarthSiege 2, not
merely a collection of parsers or an asset viewer. The current executable does
not meet that target.

The rebuild is complete only when all of the following are demonstrated:

- A user can select an original installation at runtime, launch the game, and
  navigate its shell/campaign flow without requiring the original executables.
- A representative mission can be entered, played, and exited within the
  unified process. The simulation includes the required terrain/world,
  controllable HERCs, weapons/projectiles, collision/damage, and opposing
  behavior; a static scene or diagnostic preview does not qualify.
- The game presents functional mission, cockpit/HUD, and shell views using
  correctly transformed and rendered runtime assets, rather than raw
  untransformed geometry placeholders.
- Campaign progression and save/load behavior work across an end-to-end
  mission cycle. Compatibility claims require representative original saves
  and reference behavior; until those are available, the feature must be
  clearly identified as unverified rather than marked complete.
- The release target builds and runs on the prioritized Linux platform, and
  the documented Windows and macOS targets are either validated or explicitly
  tracked as incomplete.
- Automated tests cover parsers, state transitions, simulation behavior,
  campaign/save logic, and failure cases. A runtime acceptance checklist
  verifies asset selection, shell navigation, mission play, return flow, and
  persistence using user-owned runtime data. Original copyrighted assets and
  executable code remain outside the source and distributable builds.

These are product-level acceptance criteria. The parser acceptance criteria
below only establish that parser milestone; passing them does not mean the
rebuild is finished.

## Completed milestone: read-only VOL VFS

The implementation adds bounded little-endian readers, a `VolArchive` index
and streaming API, and a `VolFileSystem` that mounts `.VOL` directories and
resolves duplicate paths by program mask and archive precedence. Stored
compression type `2` is supported; other types fail explicitly. Generated
tests cover bounds, archive corruption, reading/streaming, duplicate names,
and precedence. All local archives were mounted and a sample entry was read
successfully.

## Completed milestone: baseline runtime asset gate

Startup accepts `--data-path` and the existing `--assets` alias, then searches
the saved preference, `./orig_data`, and executable-relative candidates when
no explicit path is supplied. Before SDL initialization, it mounts the
candidate VOL archives and verifies the four shell/simulation bitmap and
palette members that the current prototype loads. Generated tests cover
missing paths/directories, case-insensitive nested VOL members, program masks,
minimum sizes, and missing manifest entries. `.gitignore` excludes retail
asset extensions and known asset directories; `.githooks/pre-commit` rejects
staged retail paths/extensions and is active in this worktree. This is only
the manifest for the current prototype, not proof that the full game asset
set is present or that the game is complete. Fresh clones must configure
`core.hooksPath` to `.githooks`.

## Completed milestone: DPL palette parser

Added a bounded parser for the observed 256-color DPL variant, including
variable-length ramp records. Unknown header and ramp-base fields are
preserved but not interpreted. The parser rejects unsupported tags/counts,
invalid ramp references, truncation, and trailing data. Generated tests cover
valid palettes and malformed boundaries; validation succeeded for all 65
local DPL resources. See [docs/formats/dpl.md](./docs/formats/dpl.md).

## Completed milestone: parse raw DBM/DBA/HBA bitmaps

Implemented bounded parsers for standalone `.DBM` records and `.DBA`/`.HBA`
arrays containing raw 8-bit bitmaps. Dimensions, pixel lengths, supported
encoding fields, record alignment, array counts, and exact member boundaries
are validated. Generated tests cover VFS loading, valid records, truncation,
invalid fields, and trailing data. The local archive inventory and the known
`CORNERS.DBA` anomaly are documented in [FINDINGS.md](./FINDINGS.md) and
[docs/formats/dbm.md](./docs/formats/dbm.md).

## Completed milestone: parse MFORMS fixed-width table

Added a bounded parser for the observed count-prefixed table of seven signed
16-bit pairs per record. Generated tests cover signed values, record count,
truncation, mismatched sizes, and trailing data. The local five-record table
matches the executable's count-and-stride reads. Static consumer evidence is
consistent with transformed placement offsets, but pair units and full
gameplay meaning remain unverified; see
[docs/formats/mforms.md](./docs/formats/mforms.md).

## Completed milestone: DTS geometry and animation structures

Added a bounded indexer for concatenated root objects using the observed
`TSShape` and `ANShape` class tags, declared body lengths, and even-byte
alignment. Added structural validation for TSShape part lists, geometry
arrays, and supported polygon records. It was validated against all 55 local
DTS resources, including the inherited TSShape geometry in all 327 TSShape
and 152 ANShape roots. TSShape points, indices, surfaces, and polygon fields
are retained. ANAnimList sequences, transitions, poses, defaults, and relation
records are parsed with bounded references; one observed frame-transition
range exception is preserved and documented rather than rejected.
Sequence-length words, fixed-width transform records, and raw BSP node and
parallel-word records are also retained without assigning unverified
semantics.
See [docs/formats/dts.md](./docs/formats/dts.md).

### Acceptance criteria

- The parser builds and is tested independently of SDL/rendering.
- Malformed data fails explicitly and never causes out-of-bounds reads or
  unbounded allocations.
- At least one representative resource can be parsed from user-selected data.
- Tests use generated fixtures; original asset data remains runtime-only.

## Subsequent milestones

1. Trace HERC data loading and update semantics before implementing gameplay.
   A `mechsys.cpp`-labeled path opens `MFORMS.DAT` and reads a 16-bit count
   followed by count × 28 bytes. The local file has count 5 and exactly five
   28-byte records. The parser exposes seven signed 16-bit pairs per record.
   One consumer selects offsets with a four-byte stride, reads three
   consecutive signed words, transforms the first two through an object's
   2x2 fixed-point basis (rounded and shifted right by 14), and adds the third
   unchanged to destination z. This is a verified 3D position-delta use in
   that call path, but the overlapping entries, units, object role, and
   gameplay meaning remain unverified. Setup code stores a pointer to a
   containing structure and that entry's sequence position in the consumer
   object; the position is within a 20-word signed sequence, and the MFORMS
   path is taken on the type-zero branch for nonnegative entries. Other type
   branches use different helpers. A static function-pointer block contains
   this routine at slot `+0x28`, which object-iteration paths dispatch through;
   the instances and operations selecting this routine are not yet identified.
   The concrete structures' roles and the entries' meaning are still unknown. The
   separate `MECHS.NAM` member is a model-name list used to populate the model
   name table; its connection to MFORMS is unestablished. Seven named sprite-set
   resources use `.dba` and all seven are present in the local simulation
   volume; their image-to-HERC
   mapping and HERC update consumers remain unresolved. A separate 85-slot
   name-pointer table uses an active-entry byte map to select matching
   fixed-size `.dat` records and `.dts` TSShape resources, then cross-references
   record bytes against shape parts. The model helper also selects matching
   `.hba` or `.dba` resources and opens `.pdg`; all 21 local 216-byte `.dat`
   records have same-basename companions with each of these extensions. Their
   field meanings and runtime role, and their relationship to MFORMS and the
   seven named sprite sets, remain unknown. The model setup passes the DAT
   sequence at offset `0x30` alongside the DTS shape and traverses/dispatches
   DTS part entries using that sequence; the codes' meanings, lookup-table
   purpose, and texture/material binding remain unknown. The active set is
   populated from indices parsed from `data\mission.var`; its table/category
   semantics remain unknown. The local installation does not include that runtime
   payload, so table boundaries need validation against user-owned mission or
   tape data. Trace those table fields and their consumers before assigning
   gameplay meaning. Transform/BSP semantics, material binding, and
   mission-data meanings likewise require consumer/callsite evidence before use.
2. Establish shell/simulation state transitions and compatible save handling.
   The in-process Shell/Simulation state tracker is implemented and tested;
   the SDL prototype enters an invented arena combat slice from a keyboard
   menu and can return to the shell. This is not a campaign flow or recovered
   EarthSiege combat. State entry/exit resources, campaign navigation, and save
   compatibility remain. The
   supplied `SAV/` directory has only a save-slot index and no `.SAV` payloads,
   so compatibility work needs representative saves and known-good behavior.
3. Build a frame-rate-independent simulation using elapsed-time updates and
   test determinism separately from rendering. `ModernClockLoop` consumes SDL
   performance-counter samples, schedules fixed 30 Hz updates, caps catch-up,
   reports dropped time, and provides an interpolation fraction. The arena
   prototype accepts `dtSeconds`, labels its invented values in SI units,
   tracks cooldowns in seconds, and interpolates previous/current render
   snapshots. It is not representative of the original game; HERC, weapon,
   terrain, and AI update logic still need investigation and implementation.
4. Select and implement the rendering backend after a focused SDL_GPU/Vulkan
   compatibility evaluation; then add 2D and 3D rendering. SDL_Renderer is
   now used for a 4:3 render loop, with the selected backend reported at
   startup. The Hangar loads a parsed original DBM/DPL background and exposes
   a clearly labeled keyboard menu for entering the Simulation prototype or
   exiting.
   Simulation loads one DBM record from a DBA with its DPL palette at runtime.
   The Simulation view renders the prototype arena and parses
   `DTS/OUTLAW.DTS` from the runtime VFS to display normalized raw group
   polygons as an experimental wireframe.
   Hierarchy, transforms, material binding, and coordinate conventions remain
   unimplemented; SDL_GPU/Vulkan evaluation is still open.
5. Add audio and briefing-video playback after codec/container support and
   licensing constraints are evaluated.
6. Add modern options and platform packaging once the relevant subsystems
   exist.

## Project-wide constraints

- Keep the implementation clean-room: no original executable code or
  copyrighted game assets in source control or distributable builds.
- Read original files only from a user-selected installation at runtime.
- Prioritize Linux first while keeping CMake, C++20, and SDL usage portable.
- Treat original format compatibility, `.SAV` compatibility, and decoding
  support as unverified until tested against user-provided files.
