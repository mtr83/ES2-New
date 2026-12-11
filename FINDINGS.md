# Findings: Foundation and Original Asset Inventory

## Verified project state

- The repository now has a CMake 3.25+ C++20 project with an `es2_core`
  library, an SDL3 application target, and CTest coverage.
- `earth_siege_2` has an SDL startup/window loop and accepts an original
  installation root, its `DATA/` directory, or CD mount through `--data-path`
  (`--assets` remains a compatibility alias).
- The selected root is persisted in SDL's per-user preference directory as
  `es2_config.toml`.
- Startup honors an explicit asset path first; otherwise it checks the
  executable's directory before saved and fallback paths, assuming the
  rebuilt executable is colocated with the original executable and game
  installation. Before SDL initialization it parses/mounts the selected
  `.VOL` archives and verifies the current prototype's required
  shell/simulation bitmap and palette members through the VFS. The VFS
  returns entries from the highest-precedence mounted archive first.
- The core includes a bounded parser for the observed 256-color DPL palette
  variant; generated fixtures test valid and malformed cases.
- The core includes bounded parsers for raw 8-bit DBM bitmaps and DBA/HBA
  arrays; generated fixtures test valid and malformed records.
- The core includes a bounded parser for the observed `MFORMS.DAT` layout:
  a 16-bit record count followed by seven signed 16-bit pairs per record.
  Generated fixtures cover signed values and malformed boundaries.
- The core includes a fixed-step arena prototype driven by the SDL
  performance-counter loop. Movement uses seconds, meters, meters per second,
  and radians per second; cooldowns are seconds and the renderer interpolates
  previous/current snapshots. These game rules and scales are invented
  placeholders, not evidence of original EarthSiege 2 mechanics.
- The core indexes DTS roots, retains TSShape geometry, and parses ANAnimList
  sequences, transitions, poses, defaults, and relation records. It also
  retains sequence-length words and raw transform and BSP records without
  interpreting their semantics.
- Core tests cover configuration round-tripping, invalid and duplicate
  settings, installation-root and `DATA/` selection, missing archives, and
  case-insensitive directory names, plus generated VFS legal-gate, clock,
  frame-cadence, cooldown, and interpolation cases.
- The `ES2/` installation directory is ignored by Git and is not included in
  CMake targets. The program parses and indexes VOL containers, supports
  selected DPL and raw DBM/DBA/HBA payload formats, and validates DTS framing
  and TSShape/ANAnimList structure. The SDL renderer displays selected
  paletted bitmaps, the invented arena vertical slice, and an experimental raw
  DTS wireframe preview. It does not recreate the original gameplay or render
  a complete transformed model.

## Local installation observed

The workspace contains `ES2/DATA/` and `ES2/VOL/`. The `VOL/` directory has
these 11 archive files:

| Archive | Size (bytes) |
|---|---:|
| `LANG0.VOL` | 51,909 |
| `SHELL0.VOL` | 8,826,962 |
| `SHLSOUND.VOL` | 2,124,648 |
| `SIMALERT.VOL` | 746,330 |
| `SIMPATCH.VOL` | 4,135 |
| `SIMSOUND.VOL` | 2,291,346 |
| `SIMVOICE.VOL` | 7,042,407 |
| `SIMVOICF.VOL` | 7,042,407 |
| `SIMVOICG.VOL` | 7,042,407 |
| `SIMVOL0.VOL` | 30,817,065 |
| `ZONES.VOL` | 1,871,877 |

All 11 archives were validated against the implemented directory schema:

- The header starts with `VOLN`, followed by a 32-bit program mask, precedence
  and directory-count bytes, and a 16-bit directory-list size.
- The directory list contains the declared number of NUL-terminated
  backslash-suffixed ASCII directory names.
- A 16-bit entry count and 32-bit table byte count precede fixed 18-byte
  records: a 13-byte NUL-padded name, directory index, and 32-bit data offset.
- Each local archive's table byte count equals 18 times the entry count. Its
  entry data begins immediately after the table.
- Entry data starts with a 9-byte prefix: compression type, signed
  little-endian content size, and two 16-bit timestamp fields, followed by
  content and a one-byte trailer. All 3,004 entries across the 11 local
  archives use stored compression type `2`; their ranges are contiguous and
  the last trailer ends at end-of-file.
- Program-mask filtering matters in the unified process: `dfn/font.dfn` occurs
  in both `SHELL0.VOL` and `SIMVOL0.VOL`, and `hmi/gm_69.wav` occurs in both
  shell and simulation sound archives. VFS reads therefore require an
  explicit shell (`0x100`) or simulation (`0x1`) mask before applying archive
  precedence.

This schema is currently validated against this local retail installation.
Compression types other than `2` are explicitly unsupported by the reader.
Trailer contents are checked when the corresponding entry is read.

Other useful top-level directories include `AVI/`, `INDEO/`, `SIMVOICE/`,
`TAPES/`, `SAV/`, and language-specific folders. Their presence does not by
itself establish codec support, format details, or save compatibility.

## Constraints and gaps to address

- `resolveAssetRoot()` checks `DATA/` and `VOL/`; startup now parses the
  archives and verifies the four resources used by the current prototype
  through the VFS. This narrow manifest does not establish that the complete
  game's assets are present.
- Legal-gate tests use generated VOL fixtures to test nested, case-insensitive
  members, program masks, missing entries, and required sizes. Original archive
  payloads remain out of tests and source control.
- The bounded binary reader, read-only VOL archive/VFS, and DPL and
  DBM/DBA/HBA parsers now exist. The renderer is limited to paletted bitmap
  textures and a raw DTS geometry preview; gameplay simulation parsing and a
  complete model renderer do not exist yet.
- The archive reader is covered by generated synthetic fixtures; original
  archives and extracted payloads are not included in tests or source control.
- The VFS was smoke-tested against all 11 supplied archives and read
  `dat/MAT0.DAT` (244 bytes) from the original volumes.
- The DPL parser was validated against all 65 `.DPL` resources from
  `SHELL0.VOL` and `SIMVOL0.VOL`; no original bytes are stored in the tests.
- All 10 standalone DBMs, 252 DBA arrays, and 51 HBA arrays match the
  supported layout. One anomalous DBA is rejected for its unexplained
  trailing bytes; see below.
- All 55 local DTS resources were indexed as 479 roots (327 TSShape and 152
  ANShape). Inherited TSShape validation covered 12,086 parts, 110,460 points,
  156,207 vertex indices, and 39,817 polygons across both root types. Geometry
  records are retained for diagnostic preview and later rendering. ANAnimList
  parsing covered 432
  sequences, 2,446 frames, 989 transitions, 13,291 poses, 1,598 defaults, and
  1,485 relations. The sequence-length and transform tables had 1,484 words
  and zero transform records; 433 BSP parts contained 3,326 retained nodes.
- The `DBSIM.EXE` class registry maps wire tags directly to callbacks:
  TSShape `0x00140008` → `0x00490c5c`, ANSequence `0x001e0001` →
  `0x004912e4`, ANAnimList `0x001e0002` → `0x00491944`, ANShape
  `0x001e0003` → `0x00492058`, and ANCyclicSequence `0x001e0004` →
  `0x00491894`. `0x0048e398` is TSGouraudPoly, not TSShape. Callbacks write
  vtables into bounded slices of a zero-initialized scratch arena; the asset
  stream is separate. Their readers establish no pose-scale, transform, or
  tick-time conversions. See [docs/formats/dts.md](./docs/formats/dts.md).
- The SDL window loop was compiled but not interactively exercised in the
  headless build environment.
- `ModernClockLoop` consumes SDL performance-counter samples and schedules a
  fixed 30 Hz simulation independent of render cadence. Catch-up is capped at
  five steps per frame, excess elapsed time is reported, and the fractional
  remainder is preserved for interpolation. `ArenaSimulation` accepts a
  seconds-based delta, uses seconds-based cooldowns, and exposes interpolated
  snapshots to rendering. Generated tests cover irregular counter values,
  catch-up, invalid input, multiple render schedules, cooldowns, and
  interpolation. These remain invented prototype mechanics.
- An in-process game-state manager defaults to the shell and accepts explicit
  shell/simulation transitions without SDL or process launching. Resource
  lifecycle, state entry/exit hooks, and save handling remain unimplemented.
- The SDL application maps Enter from the shell to simulation, Escape from
  simulation back to shell, and Escape from shell to exit. Its window title
  displays the active state, which selects the corresponding view.
- SDL_Renderer uses a 640×480 letterboxed logical canvas and reports the
  selected backend at startup. The Hangar loads and displays `DBM/BAY1.DBM`
  using the `DPL/BAY.DPL` palette from the selected shell VFS. A clearly
  labeled prototype menu overlays the Hangar image: Up/Down selects Simulation
  Preview or Exit, Enter activates the selection, and Escape exits. The
  Simulation Preview remains diagnostic and non-playable. The Simulation state
  loads the first bitmap in `DBA/MOON.DBA` with `DPL/WORLD0.DPL` as a
  terrain-texture placeholder; array record semantics have not been verified.
  It also lists DTS resources from the simulation VFS, initially selects
  `DTS/OUTLAW.DTS` when present, and allows model browsing with Left/Right in
  Simulation. The selected resource's concatenated roots are parsed and used
  to construct a normalized, slowly rotating wireframe from the first root
  containing polygons. A dummy-driver runtime check read 38
  geometry groups and 218 polygons from the parsed shape. The diagnostic
  renderer uses polygon corner spans and raw points only; its turntable and
  projection are visualization choices, not recovered game transforms. It
  does not apply part hierarchy, transforms, materials, or known game-space
  axes/scale. The dummy SDL video driver
  selected its `software` renderer during the headless runtime smoke test.
  Palette-to-RGBA conversion is factored into a core
  helper with generated color and malformed input tests; alpha is opaque
  because transparency semantics remain unknown. Runtime bitmap textures
  explicitly use nearest-neighbor scaling.
- SDL3 3.4.20 development headers and CMake configuration are installed under
  the user's local prefix, using the system-provided matching runtime library.

## DPL resource format findings

The local installation contains 65 `.DPL` resources. Each has the tag
`0f 00 28 00`, followed by a 32-bit body size equal to member size minus eight.
The body starts with a 256-entry color count and a 16-bit field that is zero
in every examined resource. Each palette record is four bytes (red, green,
blue, flags). The color table is followed by a 16-bit ramp count, a 16-bit
ramp-table base, and length-prefixed arrays of 16-bit color indices.

All 65 files parse completely under this layout: 28 have no ramps and 37 have
256 ramps; every observed ramp has 1–25 color indices. The unknown header
field and ramp-table base are zero in all examined files. RGB components are
0–63 and flags are `1` in the examined corpus; these bytes are preserved
without enforcing those values. Alternate tags, color counts, and nonzero
unknown-field/ramp-base behavior are not validated. See
[docs/formats/dpl.md](./docs/formats/dpl.md).

## DBM/DBA/HBA resource format findings

The local archives contain 10 standalone `.DBM` images, 253 `.DBA` arrays
containing 3,076 declared images, and 51 `.HBA` arrays containing 367 declared
images. Bitmap records use the tag `0e 00 28 00`, followed by a 32-bit body
length, 16-bit height and width, 8-bit depth/flags/compression fields, a
32-bit pixel length, a 16-bit embedded-color count, and pixel bytes. All
declared local records use 8-bit pixels, zero flags, raw compression, no
embedded colors, and exactly `width × height` pixel bytes. Odd-sized records
have one zero alignment byte. DBA and HBA arrays use tag `01 00 28 00`, a
32-bit body size, a 32-bit image count, and sequential aligned records.

The parser was exercised against the declared records from all 10 DBMs, 252
of 253 DBAs, and all 51 HBAs. The one rejected member,
`SIMVOL0:dba\CORNERS.DBA`, has a 2,330-byte payload whose array header declares
an end at byte 1,724. Its 24 declared records parse when restricted to that
declared extent. The remaining 606 bytes include data that has not been fully
interpreted, so they are not silently accepted as part of the declared array.
This behavior and the parser's supported subset and resource limits are
detailed in [docs/formats/dbm.md](./docs/formats/dbm.md).

Observed dimensions range from 1×1 to 640×480. These are corpus observations,
not proven format-wide maxima. Nonzero flags, compressed records, embedded
color tables, other pixel depths, and alternative layouts remain unsupported.

## Extracted DATA directory survey

The supplied `DATA/` directory contains `MISSION.STR` (147 bytes),
`MAPLABEL.STR` (195 bytes), `MAT0.DAT` (244 bytes), and `MFORMS.DAT`
(142 bytes), alongside configuration files. The first 32-bit word in each
`.STR` file equals the remaining file size. `MISSION.STR` also begins with a
16-bit value of 22 and appears to contain length-prefixed text followed by
fixed-width words; the roles and framing of those trailing values are not
established. `MAPLABEL.STR` has a different-looking header and record layout.
`MFORMS.DAT` begins with a 16-bit count of 5, followed by exactly five
28-byte records. The table is parsed as seven signed 16-bit pairs per record;
pair units and their higher-level meaning remain unverified.

This survey is not sufficient to define a mission-data parser. Do not treat
these observations as a format specification or infer gameplay semantics.
Further work needs additional independent resources or runtime/reference
behavior to establish the record boundaries and cross-references before a
parser is added. The loose `DATA/` directory does not contain
`data\mission.var`, but each of the three local `TAPES/DEMO*.TAP` files
contains a length-prefixed 2,000-byte `mission.var` component. `DBSIM.EXE`
reads exactly `0x7d0` bytes into a 1,000-word global array; script-processing
paths access those indexed 16-bit cells. This permits structural comparison
against the demo snapshots without extracting or copying their bytes. Each
tape also has unparsed bytes after the seven-file snapshot, so the component
bundle must not be mistaken for the complete tape format.

## Save-file survey

The supplied `SAV/` directory contains only `GAMEFILE.STR` (278 bytes); no
`.SAV` campaign files are present for inspection or compatibility testing.
`GAMEFILE.STR` appears to list twelve save filenames and associated display
labels, but its complete field semantics are not established.

Static disassembly of `VSHELL.EXE` provides evidence for the slot I/O flow.
The routines around `0x412a80` and `0x412bbf` use opposite stream operations
and transfer per-slot components through a shared file-copy helper at
`0x40d4d5`. The helper reads its first path and writes its second path. The
save-side callsites pass active `DATA` files as the source and per-slot files
as the destination; the load-side callsites reverse that direction. The
observed component pairs are `DATA/SCRIPT.DAT` and `SAV/SCRIPT%d.DAT`,
`DATA/MISSION.STR` and `SAV/MISSN%d.STR`, and `DATA/PLAYER.MEC` and
`SAV/PLAYER%d.MEC`. The load routine also reads structured fields from its
slot stream; the save routine writes corresponding fields. This supports a
model of slot state split across a primary stream and these component files,
but does not by itself establish the complete contents or schema of any
`.SAV` payload.

`DBSIM.EXE` separately references active `DATA` paths including
`data\results.dat`, `data\restore.dat`, `data\script.dat`, `data\player.mec`,
and `data\mission.str`. Its disassembly includes callsites operating on
`data\restore.dat` and loading active script/player paths; the inspected path
strings do not include `SAV\` slot paths. This is consistent with VSHELL
staging slot components into `DATA` before the simulation uses them, but the
precise meaning of each DBSIM file operation has not been runtime-verified.

These are static-analysis observations, not runtime-verified behavior. The
supplied installation has no `.SAV` payloads, so the index and disassembly
cannot establish the payload format, versioning, integrity checks, or
compatibility. Preserve original saves only after representative user-provided
`.SAV` files and known-good load/save behavior are available; do not generate
or overwrite save data based on these observations.

The clean-room project code also has no campaign save reader, writer, or
save-slot model. The only `load`/`save` calls related to persistence are
`loadConfig()` and `saveConfig()` in `src/core/Config.cpp`, invoked by
`src/main.cpp` for SDL's per-user `es2_config.toml`. The `Config` structure
contains only `assetRoot`; the writer truncates and rewrites that settings
file. These routines do not read or write campaign state. `GameStateManager`
tracks only the current Shell/Simulation state and keyboard commands.

`GAMEFILE.STR` is observed as packaged slot metadata: it names twelve `.SAV`
files and includes labels such as numbered slots, `RESUME`, and `TRAINING`.
The original executable contains code for reading slot metadata and for
loading/saving slot streams plus the three component-file pairs described
above. The rebuild still has no code that interprets this index or implements
campaign persistence. Implementing compatible save support requires
representative payloads and reference load/save behavior, and must not
overwrite original saves during investigation.

## Further original-game investigation

The next investigation stages will use static disassembly of the supplied
executables (`ES.EXE`, `VSHELL.EXE`, and `DBSIM.EXE`) alongside asset
cross-references. Addresses below are PE virtual addresses. These are
high-level behavioral observations only; no original implementation is being
transcribed into the rebuild.

### Findings added in this pass

- `ES.EXE` imports the Borland runtime `_spawnv` and its disassembly contains
  separate launch paths passing `vshell` and `dbsim` executable names with
  constructed argument vectors (calls at `0x4014a3` and `0x401576`). The first
  `_spawnv` argument is zero, the wait-mode value. After the child returns,
  the launcher stores that return value as its next dispatch state and loops
  through a seven-entry table at `0x40141c`: state `0` exits; states `2` and
  `5` select `dbsim`; states `1`, `3`, `4`, and `6` select `vshell`. This is
  strong static evidence that the shipped launcher coordinates sequential
  executable handoffs through child return codes. The meaning of each
  nonzero code beyond its next executable remains unknown. Its
  startup code also queries legacy Windows memory status and displays
  minimum-memory/virtual-memory errors. This confirms that the original
  distribution's launcher starts separate shell and simulation executables;
  it does not demonstrate every in-game transition or the full argument
  semantics.
- The inspected VSHELL and DBSIM import tables contain no direct `_spawnv`,
  `CreateProcess`, or `WinExec` import. This supports (but does not prove,
  given possible dynamic resolution) the launcher-owned process handoff
  model. The `VSHELL.EXE` usage string contains a `-r`/“Returning from sim”
  option; its exact relationship to the launcher's return states has not yet
  been mapped.
- `VSHELL.EXE` contains shell/career/armory/squad/map module-name breadcrumbs,
  command-line switches affecting keyboard, mouse, and sound, and references
  to campaign, mission, player, preferences, save-slot, and briefing-video
  data. These strings are useful cross-reference anchors, not proof by
  themselves of each subsystem's runtime behavior.
- `DBSIM.EXE` contains module-name breadcrumbs for `MAIN`, `INIT`, `WORLD`,
  `terrain`, `APPINPUT`, `MECHVIEW`, `GUNLIST`, `bullet`, `rocket`,
  `collide`, `damage`, `fire`, and `debris`. Startup disassembly around
  `0x45e9c0` passes active script/player/mission/restore paths through file
  helpers. The helper at `0x45cd40` copies file data in bounded chunks (up
  to `0x1f4` bytes per iteration), but the complete startup order and the
  semantic role of each input are not yet established.
- In VSHELL, the code around `0x40e9cb` opens `data\mission.var` through the
  writer stream interface and serializes data; a separate routine around
  `0x40ea59` opens the same path through the reader interface. The reader and
  writer directions are identified from their distinct stream vtables and
  file-operation methods, not from path names alone. A routine around
  `0x40eae7` opens `data\results.dat` through the reader interface. The
  exact fields and lifecycle triggers remain unknown. This establishes that
  mission variables have both read and write paths and that shell code reads
  results data, but not a stable file schema.
- DBSIM's tape path is now partially resolved. A recording path opens an
  indexed tape output in `"wb"` mode, then copies these active files into it
  in order: `data\script.dat`, `data\player.mec`, `data\mission.var`,
  `data\prefs.cfg`, `data\restore.dat`, `data\object.str`, and
  `data\keyjoy.cfg`. The helper at `0x45cc88` writes a 32-bit little-endian
  file-size value followed by each file's raw bytes, using chunks capped at
  `0x1f4` bytes.
  The playback path opens its tape source in `"rb"` mode and stages the same
  ordered entries back to those DATA paths via the helper at `0x45cd40`.
  This establishes an observed container pattern for this tape handoff only;
  it is not evidence that campaign `.SAV` files use the same structure.
  The full filename/index convention, record boundaries under truncated or
  malformed input, and when recording/playback is selected remain unresolved.
  The snapshot reader and live event capture share the 14-byte append helper
  described below; the record shape is known, but event-code meanings and the
  rest of the tape state remain open.
- DBSIM's timing path uses the imported Windows `GetTickCount` API. Timer
  setup at `0x46773c` stores an initial tick count; the service routine at
  `0x4677bc`, called from the simulation service loop around `0x45f376`,
  polls until the count reaches the previous value plus `0x28` (40 ms), then
  computes elapsed milliseconds and updates derived timing fields. The
  surrounding loop has a conditional path that can skip this wait, so this
  does not establish a universal simulation step rate or explain every mode.
  It does show OS-tick-based elapsed-time handling rather than CPU-cycle
  counting. VSHELL also calls `GetTickCount` for elapsed-time sampling and
  contains a separate busy-wait delay routine; that routine spins until its
  requested number of milliseconds has elapsed.
- DBSIM's input initialization calls WinMM `joyGetDevCapsA` for joystick
  device IDs 0 and 1 and attempts `joyGetPosEx` when capability probing
  fails. This confirms support/probing for two joystick IDs in the inspected
  path, not the complete mapping of axes/buttons to gameplay controls.
  VSHELL imports WinMM joystick enumeration, position, capability, and
  threshold APIs; the binding behavior still needs callsite tracing.
- The DBSIM service loop's simulation pass at `0x45f464` obtains an input
  snapshot from `0x45a7f4` and passes it to `0x460764` with the active
  simulation object at `0x4d256a`. The control routine reads signed words,
  pointer-selected words, and button/event bytes from that snapshot. In one
  branch it calls `0x4160dc`, which updates a signed word at object offset
  `+0x290` and delegates further work to `0x416a04`; it also calls
  `0x41a550` and `0x41a808`, which update word pairs at `+0x294/+0x298` and
  `+0x296/+0x29a` respectively, using bounds and rate values reached through
  the object data pointer at `+0x1f2`. A mode-gated branch instead passes
  values from the same snapshot to `0x41bb9c`. This connects sampled input to
  active-object state updates, but does not establish the control names,
  coordinate meanings, units, or gameplay effects of these fields.
  Separately, the action loop scans at most eight bytes from snapshot offset
  `+0x16`, stopping at zero; it rejects values `>= 0x15` and deduplicates
  accepted byte values before dispatching through the byte map at `0x4d1fbc`
  into a 21-entry switch table. The mapped cases include calls to `0x42a3f4`,
  `0x410f78`, and `0x432bc8`, virtual-method dispatches, and updates to
  control/state fields; for example, one case clears `+0x290` and sets a
  state byte at `+0x93`. This establishes the switch's raw effects but not
  the user-facing action names or binding-to-case mapping. Thus the
  input-to-HERC path is established structurally, while physical bindings,
  button meanings, and resulting movement/weapon behavior still require
  tracing.
- A lower-level DBSIM event handler around `0x45a30a` treats bit `0x80` of
  the incoming byte as a press/release distinction, clears that bit, and
  searches a 30-byte code table at `0x49eb33`. Its first 15 entries are
  `47, 48, 49, 4b, 4d, 4f, 50, 51, 32, 24, 25, 17, 4a, 4e, 39`, matching
  PC scan-code set 1 keys Home, Up, Page Up, Left, Right, End, Down, Page
  Down, M, J, K, I, keypad minus, keypad plus, and Space. The second half
  contains each corresponding make code plus `0x80` (break codes); the
  handler masks that bit before searching, so how those duplicate entries
  are intended to be used is unclear. Matched indices in the second half
  (`index >= 15`) would fold back onto the same 15 state slots, whose
  corresponding bytes are updated in the `0x4d2418` and `0x4d2436` arrays.
  With mode byte `0x4d25f5` clear, keypad plus/minus codes `0x4e`/`0x4a`
  take a separate result-2 path; Enter (`0x1c`) and Space (`0x39`) also have
  result-2 handling later in the function. The keys are identified, but
  their action names, array semantics, and downstream mapping to snapshot
  events remain unestablished.
- The builder at `0x45a4b0` consumes 14 of those key-state bytes and applies
  14 pairs of `-1`, `0`, or `+1` coefficients from `0x49eb6d`, scaled by
  `0x80`, into two signed dword pairs at `0x4d2445..0x4d2454`. Key slots
  `0..7` feed the first pair with an eight-way direction pattern; slots
  `8..13` feed the second pair. Its caller at `0x45ad20` passes the global
  output block. The `Missile` and `Tilt` reverse flags negate the second
  component of the first and second pair respectively. This confirms two
  keyboard-derived vector inputs and their raw sign-reversal targets, but
  not their physical units or complete gameplay roles. Space is slot 14 and
  is handled separately from this 14-slot vector loop.
- The snapshot builder sets destination pointers to offsets `+0x0e`,
  `+0x10`, `+0x12`, and `+0x14`; it copies selected 16-bit components from
  the two vector pairs into those four words. Conditional pointer-selected
  sources can take precedence, with the keyboard vectors used as fallbacks.
  The previously traced `Backturn` option negates snapshot word `+0x0e`
  when `+0x10` is positive. This connects the keyboard state table and
  keyjoy reverse options to concrete snapshot fields, without establishing
  the four fields' gameplay names or units.
- In the non-alternate branch of `0x460764` (mode word `0x4d2574` is zero),
  snapshot words `+0x0e` and `+0x10` are passed to `0x4160dc`, which updates
  the HERC object's `+0x290` field. Word `+0x12` is passed to `0x41a550`
  (object fields `+0x294/+0x298`), and word `+0x14` is passed to `0x41a808`
  (object fields `+0x296/+0x29a`). This links the two keyboard key clusters
  to distinct HERC-facing update paths in that mode, but does not establish
  their control names, units, or gameplay semantics. In the alternate branch,
  `0x460764` reads words through snapshot pointers at `+0x22` and `+0x26`,
  plus byte `+0x0d`, and may read `+0x14` under an additional condition. The
  snapshot-preparation path at `0x45b59c` sets those pointers to `+0x0e/+0x10`
  whenever `0x4d2574` or `0x4d25aa` is nonzero. If both are zero, an input
  selector chooses either `+0x0e/+0x10` or `+0x12/+0x14`; two global bytes
  (`0x4d237a` and `0x4d2382`) can zero the selected pair. This identifies the
  pointer targets and selection conditions; the preference-map route selector
  is traced below, while the gameplay meaning of either route remains unknown.
- The mode word `0x4d2574` is changed in several ways: action value `0x414`
  toggles it in the `0x45fdac` dispatcher when global gate `0x49ef60` is
  active; an object-transition path at `0x4601c7` sets it to `1`; and the
  lifecycle path at `0x45e1d5` loads `0x4d259c` when the selected object is
  the active simulation object, otherwise setting it to `1`. A separate
  routine toggles `0x4d259c`, but the purpose of that word and the semantic
  meaning of the mode remain unknown. Do not conflate `0x4d2574` with the
  distinct selector `0x4d2576`, which has separate set/toggle cases.
  The distinct latch `0x4d25aa` is set in two object-processing paths: one
  requires a byte at object offset `+0xa3` and signed byte `+0x41 == 3`;
  another sets it alongside `0x4d25ac` when a virtual call at slot `+0x60`
  returns `3`. It is cleared at `0x45f634` during a later collection pass.
  These conditions are traced, but the latch's purpose is still unknown.
  The separate input-profile selector `0x4d25f5` is set during setup from
  whether the word at offset `+4` of the first `data\player.mec` record equals
  `8`.
  This word is also used as that record's model index; in the supplied tapes,
  index `8` resolves to RAZOR in DEMO3. Thus the alternate lookup-table
  variant is selected for that first-record index in the observed data.
  The HERC setup path passes this flag to `0x45a258`, which supplies one of two
  12-byte default maps when its separate enable condition is set. The profiles
  are identical except entries 6 and 7: flag 0 uses `04 06`, flag 1 uses
  `0d 0e`; the caller copies these values into the HERC's map fields and
  preference slots. Since RAZOR is a flying HERC, the distinct values plausibly
  represent flight-specific controls. The binary establishes the model-based
  selection and differing values, but does not name those controls.
- The snapshot builder's first route selector is read as
  `0x4d1fbc[0x4d25fb]`; values 0, 1, and 2 respectively clear the first
  input pair, route through the first temporary pointer pair, or route through
  the second. The next two preference entries (`0x4d1fbc[0x4d25fb + 1]` and
  `+2`) apply the same three-way selection to input fields at object offsets
  `+0x15` and `+0x19`, when their source-present flags are set. The value-2
  paths can negate the corresponding field when `0x4d25f5` is nonzero.
  `0x4d25fb` lies in the PE DATA section's zero-filled virtual tail; direct
  references in DBSIM only read it, with no direct store found. Thus the
  observed bias is zero: the supplied `PREFS.CFG` bytes `01 01 02 02` occupy
  these selector slots. This traces preference values to pointer routes, but
  not to named devices or controls.
- The action loop's preferences-table lookup is indexed by slot position:
  `0x4d1fbc[0x4d25fb + 4 + slot]`, so with the observed zero bias the eight
  slots use map bytes 4..11 (`00 00 00 02 01 04 02 02` in the supplied
  `PREFS.CFG`). The raw event value is not itself the action-map index, and
  the physical identity of the event values remains unknown. The control-map
  initializer at `0x458650` also copies four map bytes at `bias + 0..3` into
  object fields `+0x45e` to `+0x461`; for each of the next eight slots, it
  scans 13 candidate bytes in one of two 104-byte tables at `0x49e619` and
  `0x49e681` (selected by `0x4d25f5`). The tables are slot-major:
  `table[slot * 13 + candidate]`. A match stores the candidate index in
  object byte `+0x462+slot`. These are structural mappings only; the control
  names remain unknown. In the default-map path, action dispatch uses
  preference entries 4..11 as its 21-case selector values, so the profile
  difference at entries 6 and 7 changes two action slots: the flag-0 profile
  selects cases 4 and 6, while the RAZOR/flag-1 profile selects cases 13 and
  14. In `0x460764`, case 13 passes `0x26` to virtual slot `+0x0c` on the
  object at global offset `+0x1e1`; case 14 calls `0x446e14` with the object
  at global offset `+0x1ed`. Case 13's handler maps event `0x26` to selecting
  child index 1 in a four-entry list; case 14 advances a selection index
  through 0..5, wrapping at six and updating the old/new entries' active
  flags. That index also selects a 13-byte row from a six-by-thirteen table at
  `0x49cbde`; each byte determines a row-specific child state. The handler
  sets child word `+0x1b` to 0 for nonzero table bytes and 2 for zero bytes.
  Constructor `0x445218` installs parent vtable `0x49cfa0`, whose action
  handler `0x44681c` routes two selector cases to `0x446e38`. This links the
  table to the shared MFD controller; the profile-to-object mapping follows
  from the six-pointer array below.
  The `MFDSelectGadget` constructor leaves `+0x38` unset, and its allocator
  zero-initializes the object. The bitmap helper returns for a null pointer,
  after which the gadget draw method still draws its label. Thus zero table
  bytes suppress the bitmap but do not hide the whole gadget; nonzero bytes
  select the bitmap at `+0x30`.
  Nonzero bitmap slots (previously interpreted as hide) in rows 0..5 are
  respectively
  `{1,7..12}`, `{4,7..12}`, `{7..12}`, `{2,3,5..12}`, `{1,7..12}`, and
  `{8,9,10,12}`. The setup helpers process four entries for the first group
  and 13 entries for the second. Constructor `0x445218` groups the latter:
  child slots 0..5 use builder `0x44741c` with descriptor selector 3; slots 6,
  7, and 10 use `0x4472e4`/selector 5; slots 8 and 9 use
  `0x4472e4`/selector 7; and slots 11 and 12 use `0x44741c`/selector 9.
  These selector values are distinct from child indices: the loop index
  0..12 is passed separately and stored at child offset `+0x28`. The selected
  value indexes a pair of descriptor arrays reached through
  `[0x49cbcc]+8`; the resulting pair is stored at child offsets `+0x30` and
  `+0x34`. The constructor lazily initializes this object
  through a path helper using embedded `mfd`, `hba`, and `dba` token data.
  The local simulation archive contains `HBA/MFD.HBA` and `DBA/MFD.DBA`;
  both arrays declare 19 bitmap records and parse exactly to their declared
  ends. Their corresponding dimensions are half-size in DBA versus HBA for
  the inspected records. The registered parser for wire tag `0x00280001`
  identifies the object as `GLBitmapArray`; it reads the count, allocates a
  pointer table at object `+8`, then fills it sequentially with parsed bitmap
  objects. Thus the constructor's selector values are confirmed zero-based
  bitmap indices: 3/4, 5/6, 7/8, and 9/10. Their HBA dimensions are 30x16,
  92x20, 54x20, and 54x20 respectively (DBA: 15x8, 46x10, 27x10, and
  27x10). Child slots 0..5 receive bitmap pair 3/4; slots 6, 7, and 10
  receive 5/6; slots 8 and 9 receive 7/8; and slots 11 and 12 receive 9/10.
  Builder `0x4472e4`'s constructor stores the selected bitmap pointers at
  `+0x30` and `+0x34`; it does not assign `+0x38`. Allocator `0x477390`
  zeroes arena allocations with `memset` and uses `calloc(size, 1)` as its
  fallback, so `+0x38` remains null. Its draw method indexes these fields
  using the word at `+0x1b`; the bitmap helper returns on a null pointer, but
  the later label draw still runs. Builder `0x44741c`'s draw method selects
  between its bitmap pair using the byte at `+0x40`; its input handler toggles
  that byte and requests a redraw. Inline class metadata identifies
  `MFDSelectGadget` with instance size `0x40` and `MFDStateGadget` with size
  `0x41`, matching the exact allocation sizes used by builders `0x4472e4` and
  `0x44741c`, respectively. On this basis, slots 0..5 and 11..12 are
  `MFDStateGadget` instances; slots 6..10 are `MFDSelectGadget` instances.
  The distinct `MFDListGadget` metadata has size `0x28` and is not either
  class constructed by this 13-child loop. Nearby inline type metadata
  includes
  `WeaponRangeGauge`, `EnergyPodGauge`, `PodWeaponGauge`, `MFDGauge`,
  `MFDStatus`, `MFDisplay`, `MFDRadar`, `MFDFlashComm`, `MFDMissileView`,
  `MFDNavMap`, `MFDSelectGadget`, `MFDStateGadget`, and `MFDListGadget`.
  The parent vtable `0x49cfa0` has RTTI at `0x49cfb0` pointing to the
  `MFDStatus` type record; constructor `0x445218` installs this vtable. Its
  profile index dispatches through six pointers at parent offsets `+0xcd`,
  `+0xd1`, `+0xd5`, `+0xd9`, `+0xdd`, and `+0xe1`. Constructor `0x445218`
  fills them in order with constructors `0x43a2e0`, `0x43f5d8`, `0x440494`,
  `0x43e70c`, `0x43a2e0`, and `0x43facc`. Their vtable RTTI links identify
  profile indices 0..5 as `MFDGauge`, `MFDRadar`, `MFDMissileView`,
  `MFDisplay`, `MFDGauge`, and `MFDFlashComm`. The profile index therefore
  maps to these six instances; the two `MFDGauge` entries are distinct
  objects, and bitmap-state rows 0 and 4 are identical, consistent with the
  repeated class. Both gauge objects use `0x42`-byte allocations and receive
  the same `parent+0xeb` constructor argument; no per-instance distinction is
  passed at these call sites. Runtime dispatch does distinguish profile
  indices 0 and 4: the input handler at `0x446729` routes both indices
  through the same branch, but for index 0 it assigns the root's `+0xb9`
  source from the cycling list at `+0x308`/`+0x318`, while index 4 assigns
  it from the global object's `+0x210` field. It then invokes the selected
  profile object's virtual method at vtable offset `+4`. Builder `0x447294`
  initializes that list from global object `+0x203` and a table at
  `0x4d044c`; `0x446f9c` advances the list cursor and wraps it at the stored
  count. This confirms distinct runtime source paths for the two gauges, but
  the semantic identity of the list entries and `+0x210` source is not yet
  known.
  A separate constructor at `0x44080c` calls
  common constructor `0x438b20`, installs vtable `0x49c95c`, and stores its
  third argument at object offset `+0xbd`. Three other constructors
  (`0x440a68`, `0x440f78`, and `0x441524`) call it and then replace the
  vtable with their own (`0x49c91c`, `0x49c8fc`, and `0x49c8d0`,
  respectively); their enclosing builders allocate objects of `0xdf`,
  `0xef`, and `0xde` bytes. This establishes a shared constructor path for
  three additional display-object types. Although `MFDNavMap` appears in the
  nearby type-name metadata, no link from that name to the derived vtables
  `0x49c91c`, `0x49c8fc`, or `0x49c8d0` has been established. Do not yet
  identify any of these constructors as the `MFDNavMap` constructor. The
  derived types' identities and parent/configuration roles remain unresolved.
  This associates the two action lists with weapon-gauge and MFD setup,
  making cockpit-display actions more likely than movement axes. The six
  profile indices now map to instantiated object classes, but the two gauges'
  display meanings and the action indices' meanings remain unresolved. The
  RAZOR profile confirms different action routing, not specific flight-control
  bindings.
  The on-line manual's MFD section (pp. 44-47)
  names the six user-facing functions and their keys: F1 Status, F2 FlashComm,
  F3 Navigation Map, F4 Radar, F5 Target Status, and F6 Missile View. It
  describes Status as component condition, Navigation Map as a heading-
  oriented topographic view, Radar as body heading/target-cone and contact
  information, Target Status as selected-target identification/damage, and
  Missile View as lock status plus manual EO-missile steering. These
  descriptions match the names `MFDRadar`, `MFDMissileView`, and
  `MFDFlashComm` directly, but the code's six-pointer order is not the manual's
  F1-F6 order; `MFDNavMap` also remains absent from that pointer list. Treat
  the manual mapping as a functional cross-check, not an index assignment,
  until the per-HERC construction and key-routing paths are connected.
  The parent setup path at `0x4324d0` constructs the `MFDStatus` object via
  `0x445218` and immediately selects index 3 with `0x446e38`. Since the manual
  identifies Radar as the default MFD page and maps it to F4, this is
  consistent with zero-based page indices, but the object at profile slot 3
  was identified by vtable RTTI as `MFDisplay` (while `MFDRadar` is slot 1).
  This is a concrete mismatch to resolve: the default-index evidence does not
  yet prove that each child class name equals its user-facing page.
  The manual's separate joystick option “MFD Display” is documented as cycling
  through the MFDs. The binary has a matching action route: `0x460e65` obtains
  the MFD controller from global offset `+0x1ed` and calls `0x446e14`, which
  increments the current index and wraps at six before calling `0x446e38`.
  The click handler `0x44681c` identifies a clicked child among the 13 child
  pointers; cases 0..5 pass that child ordinal unchanged to `0x446e38`.
  Thus cycling and direct selector clicks are confirmed, but the manual's
  F1-F6 hotkeys have not yet been mapped to those child ordinals. Keep the
  class/page mismatch open until that key route or the resource ordering is
  traced.
  The keyboard message path narrows the search: window procedure `0x465f30`
  chains key messages through filter `0x477ae0`, which translates Windows
  virtual keys using the table at `0x4a1104`. Entries for VK_F1..VK_F6
  (`0x70..0x75`) map to set-1 scan codes `0x3b..0x40`. These scan codes are
  not in the 15-key movement list at `0x49eb33`, so the manual's function
  keys do not use the already-traced movement-key callback. A separate list
  at `0x49eb5d` is registered to `0x45a47c`, which records accepted key words
  only when its recording flag is set; it does not update movement-key state.
  The filter queues events not consumed by a registered callback at
  `0x6bb734`; the path from queued function-key events to MFD page selection
  is still unproven.
  Elsewhere the snapshot builder compares map
  bytes `0x11..0x18` with `1`; the first match selects a byte for snapshot
  offset `+0x0d`. The supplied file has zero in all eight of those slots, so
  this path uses its fallback value for that file.
- DBSIM's setup path opens a stream using a path assembled with the literal
  `tap` and mode `rb`, stores it at `0x4d2566`, and sets mode word `0x4d255a`.
  The setup calls `0x45cd40` to extract seven length-prefixed files:
  `data\script.dat`, `data\player.mec`, `data\mission.var`, `prefs.cfg`,
  `data\restore.dat`, `data\object.str`, and `keyjoy.cfg`. Each entry starts
  with a little-endian 32-bit length followed by that many payload bytes.
  In the supplied tapes, the seven payload lengths are respectively
  `13520, 151/495/143, 2000, 54, 42, 0, 518` bytes; the resulting archive
  sections end at `0x3fb9`, `0x4111`, and `0x3fb1` in DEMO1, DEMO2, and DEMO3.
  When tape mode is active, snapshot function `0x45a7f4` reads 14-byte
  records and passes each to `0x453034`. That same helper is called by live
  event handling at `0x452cb4`; it appends a 14-byte record consisting of
  the first 10 bytes of the event object followed by a 4-byte caller-supplied
  timestamp. The destination count is capped at 99. This establishes that
  the repeated tape records share the live event-record shape; it does not
  identify the raw event codes or physical keys. The earlier tape header and
  other snapshot reads still need field-level mapping.
- DBSIM opens `data\prefs.cfg`, zeroes the 54-byte map at `0x4d1fbc`, then
  reads `0x36` bytes into it with the CRT `_read` wrapper. The supplied
  `DATA/PREFS.CFG` is exactly 54 bytes, with no extra header in the observed
  read path. Input dispatch indexes this map and uses its value as a selector
  in the 21-entry action switch. In the supplied file, nonzero entries are
  offsets `0, 1, 2, 3, 7, 8, 9, 10, 11, 37, 38, 40`, whose values are
  respectively `1, 1, 2, 2, 2, 1, 4, 2, 2, 1, 1, 1`. Entry 9 therefore
  yields case 4 when that map offset is polled; the case toggles the global
  word at `0x49a06e`, which movement helper `0x4160dc` consumes in its sign
  and clamp logic. Entries with value 2 dispatch `0x43349c`; that routine
  filters candidates, assigns each to one of four distance-like score bands,
  keeps up to four candidates per band in score order, then fills a
  four-pointer result list from those bands. The list's gameplay role is not
  confirmed. This connects saved
  map entries to HERC-facing state changes, but table-offset-to-physical-key
  mapping and action labels remain unknown.
- The DBSIM helper at `0x45b78c` opens `data\keyjoy.cfg` and calls the
  imported `GetPrivateProfileStringA` for `[Keyjoy]` entries `Tilt`,
  `Backturn`, `Missile`, and `Rudder`. It compares each returned value with
  `"Reverse"` using `_stricmp`, setting one of four corresponding global
  flags when they match. Their consumers perform sign changes on raw control
  state: `Tilt` negates the dword at `0x4d2451`, `Missile` negates the dword
  at `0x4d2449` on a gated path, `Rudder` negates the dword at offset `+0x19`
  from the pointer stored at `[edi]` on a gated path, and `Backturn` negates
  snapshot word `+0x0e` when word `+0x10` is positive. These targets establish
  the transformations, not the fields' units or gameplay meanings, and do not
  establish how physical buttons/axes map to logical actions. The supplied
  config uses `Default` for all four entries. The preferences map is partly
  decoded above; other `PREFS.CFG` fields or uses, if any, remain unknown.
- The inspected `DBSIM.EXE` import table includes DirectDraw, WINMM MCI, and
  Video for Windows (`MSVFW32`) APIs. This indicates legacy graphics and
  media dependencies in the binary; it does not establish which exact API
  handles each rendering or briefing path. `VSHELL.EXE` imports DirectDraw
  and WINMM as well.
- Focused combat-resource disassembly shows DBSIM resolving data entries
  named `rockets`, `mechwpn2`, `weapons`, `proj`, and `fire` through shared
  file/stream helpers. The `weapons` loader around `0x40fd38` obtains a
  signed 16-bit record count, allocates and walks a table with `0x58`-byte
  strides, and populates fields near each record's end. The `proj` loader
  around `0x40fdfc` obtains a signed 16-bit count and requests `count * 0x24`
  bytes for its table. These observations establish loader/table dimensions,
  not the meaning or units of individual fields. A routine around
  `0x46b142` resolves `fire`, reads through a stream interface, and uses a
  signed 16-bit value in allocation/read calls; its source/error label is
  `fire.cpp`. That routine is evidence of a fire-related data loader, not
  evidence of the weapon-trigger or damage algorithm. Embedded labels also
  include `bullet.cpp`, `rocket.cpp`, `collide.cpp`, and `damage.cpp`; those
  names alone do not establish their runtime behavior.
- Correction to the earlier `mechs.nam` attribution: the path formed by the
  `mechsys.cpp`-labeled code around `0x41fdb0` uses the embedded basename
  `mforms` and the extension-table pointer at `0x4a0a08`, which resolves to
  `dat`; it opens `mforms.dat`, not `mechs.nam`. It reads a 16-bit count and
  then requests `count * 28` bytes. The local loose `DATA/MFORMS.DAT` and VOL
  member `dat/MFORMS.DAT` are 142 bytes; the first word is 5, so
  `2 + 5 * 28` exactly matches the file length. This confirms the observed
  count/stride against the local resource, but the fields and units remain
  unknown. The accessor around `0x4205cc` computes an address using a first
  index times 28 and an offset of `4 * secondIndex - 4`, then returns a
  pointer into that record. Additional setup code narrows the calling
  context: `0x423b34` copies the input words at offsets `0x28` and `0x2a`
  into a destination structure at offsets 0 and 2, counts nonnegative
  entries among 20 signed words beginning at input offset `0x32`, and, when
  its type argument is zero, resolves each nonnegative entry and calls
  `0x417aa8` with the resolved pointer, destination structure, and that
  entry's position in the 20-word sequence. `0x417aa8` stores the structure
  pointer and sequence position at offsets `0x45` and `0x49` of the created
  object. Its method at `0x417898` performs the MFORMS lookup only when the
  word at object offset `0x49` is nonzero; that sequence position is the
  accessor's second index, while the word at offset `+2` of
  the pointer stored at object offset `0x45` is its first index. The method
  sign-extends the words at offsets 0, 2, and 4 into 32-bit locals; the third
  word overlaps the next four-byte-strided entry. The shared helper at
  `0x411d64` transforms the first two components with a 2x2 signed 16-bit
  basis. The helper at `0x47fedc` computes output x from basis words at
  relative offsets 0 and 4, and output y from words at offsets 2 and 6. Each
  64-bit accumulated sum has `0x2000` added before shifting right by 14; the raw
  third component is added to destination z. This establishes Q14 arithmetic
  for this basis application only, not the MFORMS fields' units or coordinate
  convention. Constructor `0x415bb0` first installs base table `0x49a54c`,
  then writes `0x49a282` at `0x415c60`; the final table's slot `+0x78` points
  to `0x417898`. The type-zero caller at `0x423c69` invokes `0x417aa8` with a
  resolved object, its parent script structure, and the sequence position.
  When object field `+0x2e` is `0xffff8000`, `0x417aa8` dispatches the position
  update through slot `+0x78` and stores the resulting three values at
  `+0x26`, `+0x2a`, and `+0x2e`. The object role and coordinate units remain
  unknown. Method `0x4187d0` (slot `+0x70`) compares an angle-like value
  derived from object position with the word at `+0x10`, then traverses 29
  two-byte entries at `+0x20e`. For nonzero entries passing a global-setting
  check, it obtains a candidate vector through slot `+0x58` (`0x41b60c`),
  compares it with an input vector using `0x492780`, and if the
  distance-like result is below a supplied threshold, dispatches a scaled
  value and entry index through slot `+0x74` (`0x417de4`). The `+0x58` method
  indexes 18-byte records through the pointer at `+0x1fa`; a zero dword at
  record offset `+0x0e` selects the object's current vector, while its other
  branch uses further lookups and transforms. These calls establish angle-,
  position-, and distance-dependent dispatch structure, not the table's
  meanings or the consumer's effect. Slot `+0x74` (`0x417de4`) validates a
  selected entry, derives per-member values from the lookup data at `+0x206`,
  and invokes each non-null member through virtual slot `+0x68`. In vtable
  `0x49a282`, slot `+0x68` is `0x42200c`, which sets a byte at pool-object
  offset `+0xb1`; this is distinct from the member callbacks. The list builder
  at `0x4175dc` uses `0x4104ec` or `0x40fff8` and creates heterogeneous members.
  Observed member vtables select one of four `+0x68` handlers:
  `0x40ee0c`, `0x40ee38`, `0x40ee90`, and `0x40ef6c`. The common `0x40ee0c`
  path calls `0x40f57c` when its value is `0x100` and member byte `+0x49` is
  clear. That routine sets the byte, clears member field `+0x10`, derives a
  transform from member and parent data, and acquires an instance from global
  pool `0x4a96c6`. Initializer `0x408860` configures this pool for `0x96`
  elements of `0x61` bytes and a separate 40-pointer cleanup queue at
  `0x4a96ca`; nearby class-name strings include `ObjPool<DEBRIS>`,
  `DEBRIS *`, and `DEBRIS`. This identifies a DEBRIS-typed pool object on
  that callback path, but not its gameplay trigger. The simulation loop at
  `0x45f5ba` walks the active list via `0x471b64` and updates each object
  through `0x408bd8`. Objects whose update reports completion are queued;
  `0x4083e0` drains that queue through `0x478538`, invoking virtual slot
  `+0x08` (`0x40f7e6`) and moving each backing node from the active list to
  the free list through `0x471abc`. The queue count is reset after draining.
  Thus allocation, per-frame update, cleanup, and pool reuse are traced,
  while the update conditions and field semantics remain unknown. Other
  callback bodies are now traced at the field-operation level: `0x40ee38`
  initializes dword `+0x7f` to 20 and applies a fixed-point decrement for
  values above 128; `0x40ef6c` stores its final argument as a word at `+0x7f`.
  `0x40ee90`, when word `+0x7b` is zero, branches on the word at the pointer
  stored at `+0x20`; state 0 performs masked random checks across argument-
  derived bins and may call `0x40f57c`, while state 2 writes
  `1024 - 102 * ((value - 128) / 25)` to word `+0x63` for values above 128.
  These effects and conditions do not identify the fields' gameplay meanings.
  The method calls
  `0x417bec` to compute a lookup-derived value, including an intermediate
  signed ratio scaled by `0x100`, and writes the result at `+0x228`. It changes
  status bytes under threshold conditions, may notify a non-null context
  through slot `+0x60`, and has a branch that redispatches `+0x74` with entry
  zero and scalar `0x7530`. Its
  direct body does not write the position-like triple at `+0x26`. A nearby
  class-name string is `ObjPool<FLYER>`, but `FLYER`'s domain meaning remains
  unknown. These findings describe state and dispatch, not gameplay semantics.
  The calls at `0x405c2d` and `0x421ed9` also
  use `0x411d64`, but obtain their vectors through different lookup helpers
  (`0x405b9c` and `0x423044` respectively), so its behavior is not unique to
  MFORMS. The separate `nam/MECHS.NAM` member is a 165-byte list of 21 names
  beginning with `OUTLAW`; DBSIM's 85-slot model
  name table is loaded from this basename and those names are used to open
  same-basename model resources. No relationship between that name list and
  this `MFORMS.DAT` table has been established.
- The member builder reads a signed-byte selector at record offset `+0x17` and
  uses it to index two caller-supplied word tables. A negative primary value
  is coerced to zero, and zero yields a null member slot. Nonzero values
  resolve a `0x58`-byte-stride metadata record rooted at `0x4a9970`; its word
  at `+0x3e` controls a secondary lookup, including special cases `0x21` and
  `0x22`; `0x21` skips those explicit lookup branches. The primary value
  `0..32` then indexes a 33-byte dispatch map at `0x4100fd`
  (`0,8,8,8,8,8,7,5,5,5,5,5,5,8,8,8,8,5,9,5,5,8,7,5,5,5,6,0,5,4,3,2,1`)
  to choose a constructor branch. The outer setup call at `0x4258a2` passes
  local arrays at offsets `+0x2a` and `+0x6a` of an `0x86`-byte input record,
  or arrays at offsets `+8` and `+0x20` of a selected `0x7e`-byte record.
  The concrete constructor `0x40e074` passes each source `0x1a`-byte member
  record to `0x40df30`, which retains it at member offset `+0x18`; a separate
  method at `0x40e0e0` reads byte `+0x07` through that pointer. This confirms
  source-record retention and narrows the lookup-array layout, but not the
  byte's meaning or the semantic names of constructor branches.
  The source records are separate from the local `0x86`-byte script rows:
  `0x4175dc` calls `0x420634`, which resolves a six-byte descriptor in the
  table rooted at `0x4a9968` using the word referenced at object offset
  `+0x1f2` plus global word `0x4a9df4`. It passes the descriptor's first word
  and dword at `+0x02` as member count and source-record pointer;
  `0x40fff8` advances by `0x1a` per member. Active model indices are compacted
  by `0x41ff10`, which increments the
  descriptor count; `0x40fecc` allocates six bytes per registered index before
  model loading. In the model-load path, `0x4201a8` gets a per-model basename,
  resolves a resource with the extension token at `0x4a0a18` (`gl`), and
  calls `0x40fee8`. That reader stores a 16-bit count and pointer to
  `count * 0x1a` bytes in the selected descriptor. All 21 local `.GL`
  resources are exactly `2 + count * 0x1a` bytes, totaling 121 member records;
  their signed selector byte at `+0x17` ranges from 0 to 9.
- Initializer `0x40fc8c` populates the global metadata tables using resource
  keys `weapons` and `proj`, with `0x58`-byte and `0x24`-byte records
  respectively. Their input headers report 33 weapon records and 27
  projectile records; the weapon loader decodes the stream into its
  in-memory records, so `0x58` is not established as the on-disk weapon-record
  width. The local VOL index contains `DAT/WEAPONS.DAT` and `DAT/PROJ.DAT`;
  static names associated with the first table include `ATC20`, `LAS100`,
  `PBEAM`, and `SHIELD`. Applying the reader's observed variable-record
  sequence consumes all 3,790 bytes of `WEAPONS.DAT` and aligns its 33 records
  with the static name table. The word at in-memory `+0x3e` indexes the
  27-record projectile table for values `0..0x1a`; only `0x21` (`ECM`) and
  `0x22` (entries `6`, `8`, `10`, `24`) use the special branches. Combining
  the name table, 33-byte dispatch map, constructors, and vtables maps
  branches 1/2/3/9 to callback `0x40ee0c`, branch 4 to `0x40ef6c`, branches
  5/7 to `0x40ee38`, and branches 6/8 to `0x40ee90`. This establishes
  projectile-selector/special-code and callback-routing roles, not the
  meanings of those special cases or callbacks. Although there are no loose
  or archived `script.dat`/`mission.var` files, the three supplied demo tapes
  each contain 13,520-byte script and 2,000-byte mission-variable components,
  plus `player.mec` snapshots used by the alternate lookup path. The tape
  recorder labels the script component `data\script.dat`, while the setup
  reader opens literal `data\script`; whether the playback/resource layer
  aliases these names is unresolved. The local `0x86`-byte rows number 18, 16,
  and 12 for DEMO1/2/3 and contain fixed lookup arrays of 32 and 14 signed
  words at `+0x2a` and `+0x6a`. Their full table values range from `-1` to 391
  and `-1` to 100 respectively. Each row's word at `+0x28` is forwarded to
  `0x415bb0` as its model index; `0x41ff00` resolves the registered model
  descriptor and `NAM/MECHS.NAM` provides its basename. The local row/model
  matches are:

  | Tape | Local model indices, names, and row counts | Selected primary-code range |
  |---|---|---|
  | DEMO1 | `1` RAPTOR2 ×1; `2` TOMAHAWK ×1; `10` STINGRAY ×1; `12` RAMSES ×7; `13` ACHILLES ×5; `17` DIABLO ×3 | `0..15` |
  | DEMO2 | `5` APOCA ×4; `13` ACHILLES ×2; `14` HYPERION ×2; `17` DIABLO ×6; `19` SCARAB ×2 | `0..24` |
  | DEMO3 | `5` APOCA ×1; `8` RAZOR ×1; `9` MONGOOSE ×5; `10` STINGRAY ×5 | `0..25` |

  All selectors in the matched `.GL` resources are `0..9`, within both local
  table widths. Applying each model's selector sequence to its matched rows
  yields nonnegative primary values no greater than the ranges above, and
  companion values from 1 to 5. The negative and greater-than-32 primary
  values occur only at unselected slots in these samples. Thus the supplied
  local row/model combinations are in bounds; arbitrary or altered data are
  not validated. The alternate `0x7e` records are loaded by `0x424308`
  from `data\player.mec`. Their word at `+6` is the length of both signed-word
  lookup arrays at `+8` and `+0x20`; the in-memory records have a `0x7e` stride.
  The three tape snapshots contain 1, 4, and 1 records with array lengths
  `[9]`, `[10, 10, 9, 9]`, and `[7]`; in-array primary values range from 3 to
  32 and companion values from 1 to 5. Each row's word at `+4` is stored as a
  model index at `localModelCount + rowIndex`; it is registered by `0x41ff10`,
  and `0x42049c` resolves registered indices through `NAM/MECHS.NAM`. This
  maps the demo rows to models: DEMO1 index 5 (`APOCA`, selector range 0..8,
  array length 9); DEMO2 indices 6, 6, 5, 5 (`OGRE`, `OGRE`, `APOCA`, `APOCA`,
  with lengths 10, 10, 9, 9 and selector ranges 0..9, 0..9, 0..8, 0..8);
  DEMO3 index 8 (`RAZOR`, selector range 0..6, array length 7). Thus the
  supplied demo pairings are in bounds and their in-range primary values do
  not exceed 32, although the constructor itself has no visible check against
  `+6`. Separately, update method `0x417de4` adds `0x13` to the
  member selector before looking up the parent runtime table at `+0x206`.
  Alternate-record setup at `0x4258d3` calls `0x415068` with the `player.mec`
  subfields at `+0x3c`, `+0x56`, and `+0x6a`; this routine builds runtime
  entries including indices `19..28` using the fixed ten-word `+0x6a` array.
  Those ten inputs are all 100 in the supplied player records. The large
  values in local script tables are not evidence for the values in this
  separate runtime structure. The builder computes the `0x40fe84` metadata
  pointer and reads `+0x3e` before
  checking the primary value against 32; larger values skip constructor
  dispatch, and `0x40fe84` has no visible upper-bound check.
- The setup's data path is now bounded to separate `mission.var` and script
  inputs. Routine `0x424308` reads `0x7d0` bytes from `data\mission.var` into
  its fixed global word array, then opens `data\player.mec` and `data\script`.
  The former supplies the alternate lookup records described above. The
  script stream provides a count to `0x423d38`, which allocates
  `count * 0x7a` bytes and stores the buffer pointer and count at globals
  `0x4a9e84` and `0x4a9e88`. A separate loader at `0x4253d8` also opens the
  literal `data\script`; the tape recorder separately lists `data\script.dat`,
  and whether the resource layer aliases the names is unresolved. While
  iterating that count, the loader reads a `0x9c`-byte record
  from the script stream and calls `0x423b34` with the current `0x7a`-byte
  destination slot and the temporary script record. The destination pointer
  advances by `0x7a` per iteration. Thus the MFORMS branch's type and selector
  come from script-record words at offsets `0x28` and `0x2a`, and its 20-word
  sequence comes from script-record offset `0x32`; the allocation count comes
  from the `data\script` stream, not `mission.var`. This connects the lookup
  setup to script-driven entity data without assigning meanings to either
  file's fields or establishing what the sequence entries represent.
- Constructor `0x415bb0`, called for an allocated type-zero pool element by
  `0x42567f`, writes `0x49a282` to the object's vptr. In the DATA section,
  the method pointer at `0x49a282 + 0x78` is `0x417898`. The setup method
  `0x417aa8` calls that exact vtable slot with the object and its temporary
  position/transform record, reaching the MFORMS consumer. After that call,
  it copies the record's three 32-bit components to object offsets `0x26`,
  `0x2a`, and `0x2e`. This confirms the constructor-to-vtable-to-method
  route and the stored three-component field, but not its units. The earlier
  `+0x28` dispatches at `0x41092e` and `0x410e8e` are separate calls and are
  not evidence for this MFORMS route. In `0x423b34`, type values 1 and 2
  instead route nonnegative sequence entries to `0x421ee8` and `0x405c3c`;
  their relationship to the type-0 MFORMS path remains unknown.
- One downstream consumer is now identified in the same vtable: slot `+0x70`
  points to `0x4187d0`. It passes the address of the object's field at `+0x26`
  and another vector pointer to `0x492828`. That helper reads two 32-bit values
  from each pointer, subtracts corresponding values, calls `0x492800`, and adds
  `0xc000` to the result. The caller compares the result against the object's
  16-bit field at `+0x10`, applies signed-magnitude handling, and compares it
  with `0x4000` before passing it onward. This confirms downstream use of the
  first two stored values in an angle-like calculation, without establishing
  their axes, units, or gameplay role. The method then checks a 29-entry word
  table and dispatches per-entry work through virtual slots `+0x58` and
  `+0x74`; the table's semantics remain unknown. Setup method `0x417aa8`
  compares the input dword at `+0x2e` with `0xffff8000` and enters the
  lookup-and-copy path only when they match. Separately, routine `0x418f74`
  copies all three dwords at object offset `+0x26`, then compares that vector
  with candidate vectors at the same offset through `0x492780`. That helper
  subtracts all three components and computes a scalar using the approximate
  norm routine `0x47dd66`; the result gates candidate selection, with a
  selected pointer stored at `+0x2b0`. This ties the third stored value to a
  three-component position-like vector and a distance-like comparison, but
  does not establish units or the object's domain role.
- The type-0 sequence resolver uses the collection rooted at `0x4a9bfe`.
  Initialization at `0x4251ac` passes element size `0x36a` to the generic
  collection builder `0x4719cc`. The builder reserves each element with an
  eight-byte list-node prefix and places it on a free list; allocation moves
  it to the active list. Indexed lookup through `0x471ba4` returns the chosen
  active element after that prefix. The selected object's storage size and
  vptr are therefore established, but its class name and domain role remain
  unknown.
- Correction to the earlier `.edg` interpretation: the extension-table pointer
  used by the loop at `0x41fe88` is the pointer at `0x4a0a28`. That loop
  iterates seven embedded basenames (`light`, `medium`, `heavy`, `enemy`,
  `apocatex`, `razortex`, `newhercs`). Mapping the pointer through the PE
  `DATA` section yields the literal extension `dba` (the neighboring table
  entry at `0x4a0a24` is `edg`). The following calls build and pass each generated
  `.dba` path to the resource-open helper. All seven corresponding
  `dba\*.dba` members are
  present in the local simulation volume, with image counts 24, 36, 41, 45,
  53, 22, and 44 respectively. This resolves the apparent missing-resource
  mismatch and establishes that these DBAs are the resources selected by this
  loader. It does not establish how their images map to HERC parts or how
  these sprite resources relate to the `MFORMS.DAT` records.
  `edg\mfdclip.edg` and `edg\hddclip.edg` are separate resources.
  Separately, `bnd\mechsys.bnd` is a 38-byte member whose format remains
  unknown. These observations do not establish HERC record fields, runtime
  HERC state, or movement/combat behavior.
- A separate initialization path around `0x42049c` obtains an 85-slot
  name-pointer table through the generic loader using the basename `mechs`,
  then visits indices 0 through 84. A byte map populated by a separate
  registration path determines which entries are active and assigns each an
  output slot. For an active entry, the loader at `0x4201a8` uses its name to
  request a fixed 0xd8-byte `.dat` record and a matching `.dts` resource; the
  latter is passed to the DTS parser for tag `0x001e0003`. The loader then
  calls `0x420090` with the parsed shape and a pointer at offset `0x30` in the
  `.dat` record. That helper scans at most 50 bytes, stopping when a byte has
  its high bit set; it uses the preceding byte values in virtual lookups
  against shape-part entries and passes per-part data to another helper. All
  21 local 216-byte `.dat` resources have same-basename `.dts` members. In 20
  records, the scanned sequence ends with `0xff`; `razor.dat` instead has 18
  zero bytes followed by `0xe8`. The scan does not stop at NUL. This
  establishes a bounded,
  signed-byte-terminated per-part lookup sequence, but not the complete `.dat`
  schema, meaning of the lookup values, runtime HERC role, or a connection to
  `MFORMS.DAT` or the seven named `.dba` resources.
- The caller at `0x4202b6` passes the parsed DTS shape instance and the `.dat`
  bytes beginning at offset `0x30` to `0x420090`. That helper builds a
  temporary table from at most 50 bytes in the DAT sequence, stopping when a
  byte has its high bit set; zero is not a terminator. Each preceding
  nonnegative value is used to query the root shape object and its listed
  parts via a virtual method; the helper then
  walks the shape's part entries and dispatches them
  through `0x41ff88`. The dispatch routine selects branches using another
  virtual method's returned value and recursively processes some child
  references. This ties the DAT sequence to DTS part traversal during model
  setup; it does not establish the part codes' meanings, the table's purpose,
  texture/material binding, or any simulation behavior.
- The per-model helper at `0x4379cc` also opens a same-basename `.hba` or
  `.dba` companion, selected by a global mode flag, and a same-basename `.pdg`
  companion. The local volume contains all three companion extensions for
  each of the 21 216-byte model `.dat` records. The helper allocates and
  converts count-driven data from these files into fixed-width runtime
  records. These are associated by basename and loader flow; the individual
  fields and how these model-specific arrays relate to the seven separately
  loaded `light`/`medium`/`heavy`/`enemy`/`apocatex`/`razortex`/`newhercs`
  `.dba` sets remain unresolved.
- `0x424308` loads `data\mission.var` as a fixed 2,000-byte block, then opens
  the `data\script` stream and processes its count-prefixed records. The
  script records are `0x9c` bytes; their type is at `+0x28`, and their 20-word
  entry sequence begins at `+0x32`. For nonnegative entries, the type-zero,
  type-one, and type-two branches set distinct 100-byte activation arrays.
  The type-zero pass calls `0x41ff10` for selected indices; that routine
  assigns compact slots in the 85-entry model map consumed by `0x42049c`.
  This ties the traced model activation path to `script.dat`, not to the
  contents of `mission.var`. The category names, entry meanings, and
  relationships to the 21 per-HERC `.dat` records or `MFORMS.DAT` remain
  unestablished. Each local demo tape embeds a 13,520-byte `script.dat`
  component, providing bounded sample input for further validation.
- Terrain/world loader disassembly around `0x42790c` formats a resource name
  from the embedded `zoneXXXX` template, resolves it with the `dba` extension,
  and passes the result to a stream/resource helper. The same routine then
  opens `grid.dat` through that helper. It allocates a terrain-related object
  with a request size of `0x129` bytes on one path and reads several 32-bit
  values into fields of that object; another path initializes values to 8,
  14, and 10 before opening `grid.dat`. These are observed input and
  allocation operations; the dimensions, coordinate units, and meaning of
  individual fields have not been independently established.
- DBSIM's embedded type/source labels include `HeightGrid`, `GridShape`,
  `TSShape`, `TSShapeInstance`, `TSTexture4Poly`, and `TSBitmapPart`, alongside
  `terrain.cpp`, `WORLD.CPP`, and `grid.dat`. Its import table includes
  `DirectDrawCreate`; GDI imports include `CreateDIBSection` and `StretchBlt`.
  This supports a legacy DirectDraw/GDI rendering and shape/texture resource
  stack, but does not show that the original renderer used a modern 3D API or
  establish the exact division of work between those APIs and internal code.

### Staged disassembly work

| Stage | Aspect | Disassembly targets and evidence to establish |
|---|---|---|
| 1 | Launch and process lifecycle | **Launcher dispatch is established statically:** `ES.EXE` waits for a child and uses its return code to choose the next executable or exit. Remaining: map the child-side meaning of return states and the VSHELL `-r` option; runtime handoffs are not verified. |
| 2 | Shell, campaign, and mission flow | Trace `career`, `game`, `shellmap`, `armory`, squad/briefing callsites; map campaign and mission metadata to active DATA files and transition triggers. `mission.var` read/write directions and a `results.dat` read path are now established; field semantics and triggers remain open. Save slot copy direction is partially established above. |
| 3 | Simulation startup and outcomes | Trace `DBSIM` initialization and consumers of `script.dat`, `player.mec`, `mission.var`, `restore.dat`, `object.str`, and `results.dat`; distinguish reads, writes, and handoff points. |
| 4 | HERC simulation and combat | Seven sprite-set lookups are confirmed to use `.dba`, and all seven local members exist; their image-to-HERC mapping remains unresolved. The `0x42049c` pass visits an 85-slot name-pointer table and loads `.dat`/`.dts` resources for entries activated by a separate byte map; all 21 local 216-byte `.dat` records have same-basename `.dts`, `.hba`, `.dba`, and `.pdg` companions. The model helper selects `.hba` or `.dba` by a mode flag and parses `.pdg` data too; fields and runtime use remain unknown. The traced registration path reads `data\script` records and uses their type/entry fields to populate activation arrays and register model indices; category semantics remain unknown. `mission.var` is separately loaded as a 2,000-byte word array and is not the source of those activation indices. A separate `mechsys.cpp`-labeled loader opens `MFORMS.DAT`; its 16-bit count and five 28-byte records match the local file size, but field meanings are unknown. The simulation-pass input snapshot now reaches active-object update methods at `+0x290`, `+0x294/+0x298`, and `+0x296/+0x29a`, and a mapped action dispatch; the fields and actions are not semantically identified. Establish the links (if any) among these resource families, then continue from those control consumers through movement, weapons, projectiles, collision, fire, damage, and debris. Identify state updates, ordering, and time-step behavior before implementing replacement logic. DBSIM uses GetTickCount and has a conditional 40 ms service wait; the universal simulation rate and scaling semantics remain unresolved. Weapon/projectile data table sizes and several resource loader paths are established, but gameplay update, collision, and damage semantics remain open. |
| 5 | Terrain, world, and rendering | Follow terrain/grid/height data and world/HERC render callsites; determine coordinate and transform flow, render passes, cockpit/HUD paths, and graphics API usage. Terrain loader resource selection (`zoneXXXX` + `dba`) and a subsequent `grid.dat` read are established; field meanings, height/coordinate interpretation, and rendering call graph remain open. |
| 6 | Input and options | Trace `APPINPUT`/shell device code and `prefs.cfg`, `keyjoy.cfg`, language/config references; identify defaults, bindings, persistence, and input-device behavior. DBSIM probes WinMM joystick IDs 0 and 1, and its simulation pass traces a sampled input snapshot into active-object update fields and a mapped action dispatch. `PREFS.CFG` is confirmed as a 54-byte map; the bias is zero-initialized and the eight action slots use bytes 4..11 to select values for the 21-case switch. The first three preference entries select among three input-pair routing behaviors, but named control/device meanings remain unknown. A 15-key PC scan-code set and its state slots are identified, but their mapping to snapshot event bytes and named gameplay actions remains unknown. The supplied values, a case-4 controller effect, and a case-2 distance-band candidate routine are established. Tape playback reads 14-byte time-tagged event records through the same append helper as live event capture; raw snapshot-event meanings and remaining tape-header/state fields remain unresolved. The `0x4d2574` mode's toggle/set paths and snapshot pointer targets are now traced structurally, but the mode's meaning and relationship to actual devices remain unknown. The `keyjoy.cfg` parser and consumers confirm four reverse toggles and their raw sign-change targets. |
| 7 | Audio and video | Follow sound configuration, SOS/DirectSound or WINMM use, AVI/MCI/VfW callsites, and asset references; separate playback control from codec/data decoding. |
| 8 | Progression, reports, and replay | **Tape handoff is partially established:** seven ordered DATA files are length-prefixed and copied to/from tape streams; playback event records share the live recorder's 14-byte append format. Continue with tape naming/selection, raw event-code meanings, report screens, mission results, campaign updates, and `restore.dat` lifecycle; do not generalize this tape container to campaign saves. |

Each stage should record the functions/call sites examined, the evidence
supporting direction and behavior, unresolved alternatives, and the next
cross-reference needed. Strings and source-file breadcrumbs alone will remain
leads, not conclusions. Runtime claims and format compatibility remain
unverified until they can be checked against a clean reference run and
representative data. No additional reference game data should be generated or
modified during this analysis.

## Immediate recommendation

Both local `0x86`-byte rows and alternate `player.mec` rows now map to their
models in the supplied demos, and all matched selectors are in bounds. The
DEBRIS pool is traced through update, cleanup, and reuse, and the input
snapshot taken in the simulation pass is connected to active-object state
updates. The action switch, eight preference-selected slots, one
preferences-map-to-controller path, and the four keyjoy reverse flags' raw
sign-change targets are also traced. The zero preference-map bias and action
slot bytes are established; next identify the event-slot source and physical
control identities, then connect remaining action IDs to movement/weapon
effects and runtime-table callbacks to observable
behavior. Keep callback argument and field meanings tentative until that
evidence is established.
`ObjPool<FLYER>` and `ObjPool<DEBRIS>` are identified by nearby class-name
strings, but the meaning of `FLYER`, the member fields, and the callback
trigger's gameplay meaning remain unresolved. The input mode toggle/set paths
and snapshot pointer targets are now established, but the mode's meaning,
pointer-selector source, and mapping to physical devices are unresolved. The
Q14 basis arithmetic and type-zero
setup path are established, but world units, axes, and 20-word sequence
semantics remain unknown. In parallel, trace per-model DAT/DTS part-table
consumers into update/render callers and determine how the seven named `.dba`
resources are selected. The script-driven activation and registration
flow and a three-component candidate-distance path are established
structurally, but category meanings, asset binding, and the
`.dat`/`.hba`/`.dba`/`.pdg` field semantics and relationship to `MFORMS.DAT`
remain unknown. The earlier `.edg` interpretation was incorrect: the loader's
extension pointer resolves to `.dba`, and all seven named archives exist
locally. Current evidence is not enough to implement authentic HERC movement
or combat without inventing undocumented behavior.
