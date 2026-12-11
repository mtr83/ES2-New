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

Startup accepts `--data-path` and the existing `--assets` alias, then checks
the executable's directory first when no explicit path is supplied, assuming
the rebuild is colocated with the original game executable and installation.
The saved preference, `./orig_data`, and executable-relative `orig_data`
remain fallbacks. Before SDL initialization, it mounts the candidate VOL
archives and verifies the four shell/simulation bitmap and palette members
that the current prototype loads. Generated tests cover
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
   2x2 signed-16 basis using a `+0x2000` adjustment and a right shift by 14,
   and adds the third unchanged to destination z. This is a verified 3D
   position-delta use in
   that call path, but the overlapping entries, units, object role, and
   gameplay meaning remain unverified. Setup code stores a pointer to a
   containing structure and that entry's sequence position in the consumer
   object; the position is within a 20-word signed sequence, and the MFORMS
   path is taken on the type-zero branch for nonnegative entries. Other type
   branches use different helpers. The type-zero pool constructor `0x415bb0`
   sets the object's vptr to `0x49a282`; its slot `+0x78` is `0x417898`, and
   `0x417aa8` dispatches through that slot into the MFORMS consumer. This
   confirms the dispatch path; its three-component result is stored at object
   offsets `0x26`, `0x2a`, and `0x2e`. The same table's slot `+0x70`
   (`0x4187d0`) derives an angle-like comparison from the first two values and
   traverses 29 two-byte entries. Nonzero entries passing a global-setting
   gate produce candidate vectors through slot `+0x58` and, when a
   distance-like result is below a supplied threshold, dispatch a scaled value
   through slot `+0x74`; table semantics and downstream effect remain unknown.
   A separate search routine reads all three
   components and compares candidate vectors through an approximate
   distance-like metric, tying the stored triple to a position-like value.
   Setup compares the input third value with sentinel `0xffff8000` to gate the
   lookup-and-copy path. Slot `+0x74` (`0x417de4`) applies per-member values
   through virtual slot `+0x68`, updates a scaled value at `+0x228`, and
   changes state bytes; its direct body does not write the position-like
   triple. The member list is heterogeneous, with observed `+0x68` handlers
   `0x40ee0c`, `0x40ee38`, `0x40ee90`, and `0x40ef6c`. The common handler can
   acquire an object from a pool whose nearby class-name strings identify
   `ObjPool<DEBRIS>`; its trigger's gameplay meaning remains unknown. A nearby
   string identifies `ObjPool<FLYER>`, without establishing `FLYER`'s role.
   Member construction now has a traced selector chain from record byte
   `+0x17` through two caller tables and a 33-entry dispatch map. All 21 local
   `.GL` resources match the count-plus-`0x1a`-byte-record layout, totaling
   121 records whose selectors are 0..9. Applying those raw constructor
   indices to the local `0x86`-byte script rows resolves each row's `+0x28`
   word as its model index. DEMO1 maps 18 rows to RAPTOR2, TOMAHAWK, STINGRAY,
   RAMSES, ACHILLES, and DIABLO; DEMO2 maps 16 rows to APOCA, ACHILLES,
   HYPERION, DIABLO, and SCARAB; DEMO3 maps 12 rows to APOCA, RAZOR, MONGOOSE,
   and STINGRAY. Their matched selectors are within the fixed 32- and 14-word
   arrays, and selected primary-code ranges are 0..15, 0..24, and 0..25.
   The alternate `0x7e` records are loaded from `player.mec`; demo rows have
   7, 9, or 10 lookup entries with in-range primary values no greater than 32.
   Each row's `+4` model index is registered and resolved through
   `NAM/MECHS.NAM`: DEMO1 maps index 5 to APOCA; DEMO2 maps 6, 6, 5, 5 to
   OGRE, OGRE, APOCA, APOCA; DEMO3 maps index 8 to RAZOR. These supplied
   pairings fit, but the constructor has no visible length check for arbitrary
   or mismatched data.
   The update path offsets selectors by `0x13`; alternate-record setup
   populates its runtime table from player-record fields, including ten fixed
   values at `+0x6a`. Callback field effects are partly traced. The DEBRIS
   pool is traced from allocation through per-frame update, queued cleanup,
   and free-list reuse; the trigger's gameplay meaning and object-field
   semantics remain unknown.
   The global metadata
   tables decode 33 weapon and 27 projectile records from `weapons` and `proj`
   resources, linking this dispatch to weapon/projectile metadata. The member
   constructor also retains the source `0x1a`-byte record pointer at `+0x18`;
   a separate method reads its byte `+0x07`, whose meaning is unresolved.
   Those source records come from six-byte descriptors rooted at `0x4a9968`,
   selected using an object field at `+0x1f2` and global offset `0x4a9df4`;
   the model-load path fills descriptors from a per-model resource resolved
   with the `gl` extension token and stores `count * 0x1a` source bytes. Local
   row/model pairing is resolved for the supplied demos, but script-path
   naming (`data\script` versus the tape's `data\script.dat`) and record-field
   semantics remain unresolved.
   The transform's Q14 arithmetic is established, but coordinate axes, units,
   and the object's gameplay role remain unknown. The type-zero resolver uses
   a collection whose elements are `0x36a` bytes, with an eight-byte list-node
   prefix and separate free/active lists.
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
   purpose, and texture/material binding remain unknown. The traced active-set
   registration is populated from `data\script` records (type at `+0x28`,
   twenty signed entries at `+0x32`), not from `mission.var`. The three local
   demo tapes contain 2,000-byte `mission.var` and 13,520-byte `script.dat`
   snapshots, allowing structural checks without extracting runtime assets;
   the tape tails and category semantics remain unparsed. Trace those table
   fields and consumers before assigning gameplay meaning. The DBSIM simulation
   pass now connects its input snapshot to the active simulation object:
   `0x460764` dispatches values to update fields at `+0x290`, `+0x294/+0x298`,
   and `+0x296/+0x29a`, and processes a mapped action list. Their control
   names and most effects remain unknown. The action loop processes at most
   eight event slots; with the zero-initialized preference bias, its values
   come from map bytes 4..11, not from the raw event value. Tape setup
   extracts seven length-prefixed DATA files. The snapshot path reads 14-byte
   time-tagged event records through the same append helper as live event
   capture. Supplied tape section lengths and end offsets are verified.
   A lower-level handler maps a table of 15 PC keyboard make codes (and
   matching break-code bytes) onto 15 state slots; the keys are identified,
   but their action names and relation to snapshot event bytes remain open.
   The vector builder consumes 14 slots into two signed dword pairs, with
   the first eight keys forming an eight-way directional pattern; their
   selected components feed snapshot words `+0x0e`, `+0x10`, `+0x12`, and
   `+0x14` unless conditional pointer-selected sources take precedence.
   In non-alternate mode, the first pair reaches `0x4160dc`/object `+0x290`;
   the second reaches `0x41a550` and `0x41a808`/object fields
   `+0x294..+0x29a`. Their gameplay meanings and units remain open. The
   alternate input branch now has its pointer targets and selection conditions
   traced: mode word `0x4d2574` can toggle or be set during object transitions,
   while the snapshot points at `+0x0e/+0x10` or `+0x12/+0x14` depending on
   mode and a selector drawn from the preference map. Its 0/1/2 branches
   choose or clear input pairs; the bias is zero-initialized, but named
   controls/devices and mode meaning remain unknown. The alternate preference
   lookup table is selected when the first `player.mec` record's model index
   is 8 (RAZOR in the supplied DEMO3 tape). Each of the eight preference
   slots scans 13 candidates in a slot-major table and stores the matched
   candidate index. The HERC setup passes the RAZOR selector to a default-map
   helper: the two profiles differ only in entries 6 and 7 (`04 06` versus
   `0d 0e`), which route two action slots to switch cases 4/6 versus 13/14.
   Case 13 selects child 1 in a four-entry group associated with weapon-gauge
   setup. Case 14 cycles
   six profiles in a six-by-thirteen table that controls 13 child states;
   nearby type names identify MFDGauge/MFDStatus components. This supports a
   cockpit-display mapping rather than movement-axis mapping, but exact
   row-to-view and index-to-gauge meanings remain unresolved. The 13-child
   constructor passes its child index separately from selectors 3/5/7/9.
   The `GLBitmapArray` parser for wire tag `0x00280001` fills a pointer table
   sequentially, confirming that the selectors address bitmap pairs 3/4, 5/6,
   7/8, and 9/10 in `MFD.HBA`/`MFD.DBA`; the selected pair is stored on each
   child. The `MFDSelectGadget` draw path indexes three fields via `+0x1b`;
   the row-switch handler sets that value to 0 or 2. Field `+0x38` is
   zero-initialized, and the bitmap helper skips null pointers, so zero table
   bytes suppress the bitmap but not the later label draw. The
   `MFDStateGadget` draw path selects its bitmap pair via `+0x40`, which its
   input handler toggles. Their allocation sizes
   match the metadata sizes for `MFDSelectGadget` (`0x40`) and
   `MFDStateGadget` (`0x41`), respectively; `MFDListGadget` (`0x28`) is a
   separate class. The six profile indices map to `MFDGauge`, `MFDRadar`,
   `MFDMissileView`, `MFDisplay`, `MFDGauge`, and `MFDFlashComm`; `MFDStatus`
   is the parent controller and `MFDNavMap` is not in this list. The two
   `MFDGauge` slots have distinct runtime source paths (profile 0 reads its
   cycling list; profile 4 reads the global object's `+0x210` field). A shared
   constructor path at `0x44080c` feeds constructors `0x440a68`, `0x440f78`,
   and `0x441524`, which install final vtables `0x49c91c`, `0x49c8fc`, and
   `0x49c8d0`, respectively. Link those vtables to their RTTI names and parent
   contexts before identifying any as `MFDNavMap`. Use the on-line manual's
   F1-F6 function list (Status, FlashComm, Navigation Map, Radar, Target
   Status, Missile View; pp. 44-47) and the constructor's default selection
   of index 3 to resolve the mismatch between the probable F4/Radar index and
   the RTTI class at slot 3. The generic MFD-cycle action and click-selector
   path are now identified. Window procedure `0x465f30` translates VK_F1..F6
   to scan codes `0x3b..0x40`, but those are not in the movement-key callback;
   unmatched keys enter the generic event queue. Trace that queue/UI path to
   `0x446e38` before assigning page roles. Locate the missing `MFDNavMap`
   construction path and map the gauges to their on-screen roles. Then return to the
   `0x448cc8` layout function to test its relationship to the MFD profile
   objects.
   The separate `0x4d25aa`
   latch's set/clear
   conditions are traced, but its purpose is unresolved. The remaining tape
   header/state fields are also open.
   `PREFS.CFG` is a 54-byte map read
   directly into the action lookup table; one entry selects a case that
   toggles a word consumed by the HERC controller, and another rebuilds a
   four-band candidate ranking that feeds a four-pointer result list, with
   gameplay role unknown. The table-offset-to-key mapping and remaining action effects are
   open. The `Tilt`, `Backturn`, `Missile`, and `Rudder` keyjoy options are
   confirmed reverse toggles. Their raw sign-change targets are documented in
   [FINDINGS.md](./FINDINGS.md). Next map the preference-selected input-pair
   routes and action IDs to named controls/devices, then continue into
   movement and weapon behavior.
   Transform/BSP semantics, material binding,
   and mission-data meanings likewise require consumer/callsite evidence
   before use.
2. Establish shell/simulation state transitions and compatible save handling.
   The in-process Shell/Simulation state tracker is implemented and tested;
   the SDL prototype enters an invented arena combat slice from a keyboard
   menu and can return to the shell. This is not a campaign flow or recovered
   EarthSiege combat. State entry/exit resources, campaign navigation, and save
   compatibility remain. SDL initialization, window, renderer, and loaded
   textures now use scoped ownership so post-initialization failures release
   resources in dependency order. The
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
   startup. Prototype Hangar and Simulation drawing paths now live in
   `src/ui/PrototypeViews.cpp`; VFS-to-texture conversion, DTS preview loading,
   and loaded resource ownership live in `src/ui/PrototypeAssets.cpp`;
   prototype input, state transitions, and fixed-step simulation updates live
   in `src/ui/PrototypeRuntime.cpp`.
   `src/core/RuntimeAssetSetup.cpp` owns data-root candidate search, VOL
   mounting, and the prototype's required-resource gate. `main.cpp` coordinates
   configuration, SDL startup, runtime texture/model loading, and frame
   rendering.
   The Hangar loads a parsed original DBM/DPL background and exposes a clearly
   labeled keyboard menu for entering the Simulation prototype or exiting.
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

## Full release path

Treat a release as a gated sequence after the prototype milestones above; do
not label the application release-ready while any required game-flow or
platform acceptance criterion is incomplete.

1. **Close the implementation blockers.** Resolve or explicitly scope the
   remaining mission/script, HERC, world/rendering, campaign/save, audio, and
   video unknowns in [FINDINGS.md](./FINDINGS.md). Obtain representative,
   user-owned reference data and behavior before making compatibility claims.
   Keep unsupported formats and unverified behavior explicit in the product.
2. **Complete one end-to-end game cycle.** Implement and test startup from a
   user-selected asset directory, shell navigation, campaign/mission entry,
   playable combat, mission results, return to shell, and persistence. Validate
   representative original saves only when safe samples and known-good
   reference behavior are available; never overwrite user originals during
   tests.
3. **Finish user-facing subsystems.** Replace diagnostic rendering with the
   verified asset hierarchy, transforms, materials, terrain, cockpit/HUD, and
   hangar flows. Complete controls, modern options, audio, and briefing video
   only for formats and codecs that pass the licensing and technical review.
4. **Harden runtime and failure behavior.** Exercise invalid/missing asset
   paths, corrupt or unsupported resources, interrupted loads, save failures,
   and device/backend errors. Provide actionable diagnostics, safe recovery,
   and no silent compatibility fallbacks. Verify timing, simulation
   determinism, resource cleanup, and performance against agreed target
   hardware and resolutions.
5. **Validate every supported platform.** From clean checkouts, configure,
   build, test, install, and launch the release candidate on the prioritized
   Linux distributions and each claimed Windows/macOS toolchain. Verify asset
   discovery, input, display modes, audio/video availability, and save
   locations on each target. Remove or clearly mark any platform that cannot
   pass its release gate.
6. **Create and inspect distributable packages.** Add installation rules and
   platform packaging for the formats selected after platform validation.
   Build packages from a clean environment; verify launchers, dependencies,
   permissions, config/log locations, and upgrade/uninstall behavior. Inspect
   every package to ensure it contains no original game assets, executables,
   saves, or other user-provided files.
7. **Run release-candidate quality gates.** Pass parser/unit tests,
   integration and end-to-end tests, static analysis, and supported-platform
   builds. Run the runtime acceptance checklist with user-owned data, review
   crash/error logs, and record any known limitations. Fix release-blocking
   defects and rerun the affected gates.
8. **Prepare release materials and publish.** Update installation, asset
   setup, controls, options, troubleshooting, platform support, and
   compatibility documentation. Produce release notes and dependency/license
   notices, record package hashes, and publish only the verified candidate
   artifacts. Preserve the test results and supported-platform matrix for
   post-release support.

## Project-wide constraints

- Keep the implementation clean-room: no original executable code or
  copyrighted game assets in source control or distributable builds.
- Read original files only from a user-selected installation at runtime.
- Prioritize Linux first while keeping CMake, C++20, and SDL usage portable.
- Treat original format compatibility, `.SAV` compatibility, and decoding
  support as unverified until tested against user-provided files.
