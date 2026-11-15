# Findings: Foundation and Original Asset Inventory

## Verified project state

- The repository now has a CMake 3.25+ C++20 project with an `es2_core`
  library, an SDL3 application target, and CTest coverage.
- `earth_siege_2` has an SDL startup/window loop and accepts an original
  installation root, its `DATA/` directory, or CD mount through `--data-path`
  (`--assets` remains a compatibility alias).
- The selected root is persisted in SDL's per-user preference directory as
  `es2_config.toml`.
- Startup resolves explicit, saved, and default asset candidates; before SDL
  initialization it parses/mounts the selected `.VOL` archives and verifies
  the current prototype's required shell/simulation bitmap and palette
  members through the VFS. The VFS returns entries from the
  highest-precedence mounted archive first.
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
parser is added. The local installation does not contain the `data\mission.var`
payload that DBSIM opens during mission initialization; it is referenced by
the executable and staged by the tape path, but its runtime contents cannot be
compared against the parser's table reads here.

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
- The supplied `DATA/KEYJOY.CFG` is a small text configuration with a
  `[Keyjoy]` section and `Tilt`, `Backturn`, `Missile`, and `Rudder` entries,
  each set to `Default`; adjacent comments describe a corresponding
  `Reverse` behavior. VSHELL/DBSIM binaries reference these strings and
  `data\keyjoy.cfg`, but the complete option parser and the mapping from
  logical controls to physical buttons/axes are not established yet. The
  separate `PREFS.CFG` supplied here is binary data and has not been decoded.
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
  `0x411d64` transforms the first two components with four signed 16-bit
  values from an object transform basis, rounding the accumulated products
  before shifting right by 14, then adds those results to destination x/y.
  It adds the third input component unchanged to destination z. This
  establishes the lookup's structural use in one setup path, but not the
  structures' domain roles, units, why entries overlap, or higher-level
  gameplay meaning. The calls at `0x405c2d` and `0x421ed9` also
  use `0x411d64`, but obtain their vectors through different lookup helpers
  (`0x405b9c` and `0x423044` respectively), so its behavior is not unique to
  MFORMS. The separate `nam/MECHS.NAM` member is a 165-byte list of 21 names
  beginning with `OUTLAW`; DBSIM's 85-slot model
  name table is loaded from this basename and those names are used to open
  same-basename model resources. No relationship between that name list and
  this `MFORMS.DAT` table has been established.
- The setup's data path is now bounded to two separate inputs. The
  `0x424308` `mission.var` loader reads a count and passes it to `0x423d38`,
  which allocates `count * 0x7a` bytes and stores the buffer pointer and count
  at globals `0x4a9e84` and `0x4a9e88`. A separate loader at `0x4253d8` opens
  `data\script.dat`; while iterating that count, it reads a `0x9c`-byte record
  from the script stream and calls `0x423b34` with the current `0x7a`-byte
  destination slot and the temporary script record. The destination pointer
  advances by `0x7a` per iteration. Thus the MFORMS branch's type and selector
  come from script-record words at offsets `0x28` and `0x2a`, and its 20-word
  sequence comes from script-record offset `0x32`; the loop count/storage
  capacity comes from `mission.var`. This connects the lookup setup to
  script-driven entity data without assigning meanings to either file's
  fields or establishing what the sequence entries represent.
- The `0x417898` code address also appears at offset `+0x28` in a contiguous
  static function-pointer block beginning at `0x49a2d2`. Two runtime paths
  (`0x41092e` and `0x410e8e`) dispatch through an object's function-pointer
  slot at `+0x28` while iterating or checking object pointers. This establishes
  a possible runtime dispatch route for the position operation, but not that
  either path dispatches to `0x417898` for a particular object or what the
  calling operation represents. In `0x423b34`, type values 1 and 2 instead
  route nonnegative sequence entries to `0x421ee8` and `0x405c3c`; their
  relationship to the type-0 MFORMS path remains unknown.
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
- The registration path at `0x424308` opens the embedded path
  `data\mission.var`. It reads multiple count-prefixed tables; later loops use
  indices from those tables to set entries in three separate 100-byte
  category/active arrays. A subsequent pass converts selected table indices
  into registration calls to `0x41ff10`, which assigns a compact slot in the
  85-entry model map consumed by `0x42049c`. This ties the active model set to
  `mission.var` data, but the table names, field meanings, and category
  semantics are not established by this trace. It does not show that the
  21 per-HERC `.dat` records or `MFORMS.DAT` are mission-file records.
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
| 4 | HERC simulation and combat | Seven sprite-set lookups are confirmed to use `.dba`, and all seven local members exist; their image-to-HERC mapping remains unresolved. The `0x42049c` pass visits an 85-slot name-pointer table and loads `.dat`/`.dts` resources for entries activated by a separate byte map; all 21 local 216-byte `.dat` records have same-basename `.dts`, `.hba`, `.dba`, and `.pdg` companions. The model helper selects `.hba` or `.dba` by a mode flag and parses `.pdg` data too; fields and runtime use remain unknown. The registration pass reads `data\mission.var` and uses indices from its tables to populate activation arrays and register model indices, but table and category semantics remain unknown. A separate `mechsys.cpp`-labeled loader opens `MFORMS.DAT`; its 16-bit count and five 28-byte records match the local file size, but field meanings are unknown. Establish the links (if any) among these resource families, then trace MECH update callsites alongside input, movement, weapons, projectiles, collision, fire, damage, and debris. Identify state updates, ordering, and time-step behavior before implementing replacement logic. DBSIM uses GetTickCount and has a conditional 40 ms service wait; the universal simulation rate and scaling semantics remain unresolved. Weapon/projectile data table sizes and several resource loader paths are established, but gameplay update, collision, and damage semantics remain open. |
| 5 | Terrain, world, and rendering | Follow terrain/grid/height data and world/HERC render callsites; determine coordinate and transform flow, render passes, cockpit/HUD paths, and graphics API usage. Terrain loader resource selection (`zoneXXXX` + `dba`) and a subsequent `grid.dat` read are established; field meanings, height/coordinate interpretation, and rendering call graph remain open. |
| 6 | Input and options | Trace `APPINPUT`/shell device code and `prefs.cfg`, `keyjoy.cfg`, language/config references; identify defaults, bindings, persistence, and input-device behavior. DBSIM probes WinMM joystick IDs 0 and 1. The supplied keyjoy config documents four reversal toggles, while physical control mapping remains to be traced; binary `PREFS.CFG` remains undecoded. |
| 7 | Audio and video | Follow sound configuration, SOS/DirectSound or WINMM use, AVI/MCI/VfW callsites, and asset references; separate playback control from codec/data decoding. |
| 8 | Progression, reports, and replay | **Tape handoff is partially established:** seven ordered DATA files are length-prefixed and copied to/from tape streams. Continue with tape naming/selection, report screens, mission results, campaign updates, and `restore.dat` lifecycle; do not generalize this tape container to campaign saves. |

Each stage should record the functions/call sites examined, the evidence
supporting direction and behavior, unresolved alternatives, and the next
cross-reference needed. Strings and source-file breadcrumbs alone will remain
leads, not conclusions. Runtime claims and format compatibility remain
unverified until they can be checked against a clean reference run and
representative data. No additional reference game data should be generated or
modified during this analysis.

## Immediate recommendation

Continue the MFORMS trail by identifying which constructed object instances
use the function-pointer block containing `0x417898` and which runtime path
dispatches to it; the `+0x28` slot is used by object-iteration paths, but
concrete dispatch targets remain unverified. Setup code ties its selector to
the position of a nonnegative entry in a 20-word input sequence, but the entry
and selector semantics remain unknown. In parallel
within the HERC simulation
milestone, trace per-model DAT/DTS part-table consumers into update/render
callers and determine how the seven named `.dba` resources are selected. The
`mission.var`-driven activation and registration flow is established, but its
category meanings and the `.dat`/`.hba`/`.dba`/`.pdg` field semantics and
relationship to `MFORMS.DAT` and the seven separately loaded sprite sets
remain unknown. The earlier `.edg` interpretation was incorrect: the loader's
extension pointer resolves to `.dba`, and all seven named archives exist
locally. Current evidence is not enough to implement authentic HERC movement
or combat without inventing undocumented behavior.
