# Initial rendering backend

The application currently uses SDL3's `SDL_Renderer` API with automatic
backend selection and reports the selected renderer at startup. The
640×480 logical canvas uses letterboxing, preserving a 4:3 frame on wider
windows. In the Hangar state, the application reads `DBM/BAY1.DBM` and
`DPL/BAY.DPL` from the user's simulation-independent shell VFS, validates them
with the existing bitmap and palette parsers, expands the observed 6-bit RGB
palette to RGBA, and uploads a runtime texture with nearest-neighbor scaling.
No original resource bytes are copied into the build or source tree. The
conversion helper validates
dimensions, pixel storage, palette completeness, and the observed component
range; generated tests cover color expansion and malformed inputs. Output alpha
is fully opaque because the meaning of palette flags/transparency has not been
established. A small overlay identifies the screen as a rebuild prototype and
provides a keyboard menu: Up/Down selects the Simulation prototype or Exit, Enter
activates the selection, and Escape exits. The Simulation state now includes
an invented combat vertical slice; it is still not the original game's
playable combat or campaign.

The Simulation state loads the first record from `DBA/MOON.DBA` with
`DPL/WORLD0.DPL` and displays it as a terrain-texture placeholder behind a
procedural HUD/grid. The array index has not been semantically verified, so
this is an asset-loading/rendering smoke test rather than a reconstruction of
mission terrain. The fixed 30 Hz loop advances the prototype arena simulation;
the renderer interpolates actor and projectile positions from previous/current
snapshots using the accumulator fraction. The accumulator resets while outside
the simulation state.

The simulation view lists `.DTS` resources from the simulation VFS and parses
the selected resource's concatenated roots using the supported
TSShape/ANShape subset. `OUTLAW.DTS` is the initial selection when present;
Left/Right browse the available models while in Simulation, and the window
title and the in-view label identify the selection. Plus/Equals and Minus zoom
the preview between 0.5× and 3×; `0` restores 1×. The model preview is clipped
to its panel so zooming cannot cover the surrounding HUD. In addition to arena
controls (W/S move, A/D turn, Space fire), `J`/`L` rotate the diagnostic
projection manually in 15-degree steps and stop its automatic turntable; `T`
toggles automatic rotation, and `R` resets the angle, restarts the arena, and
resumes auto-rotation. These are prototype/inspection controls, not recovered
game bindings.
A normalized wireframe is created from the first root containing polygons.
Polygon corner spans reference retained point-index arrays, so the preview
uses only those parsed fields. It is intentionally an untransformed diagnostic
view: part hierarchy, transforms, material/surface interpretation, axis
conventions, and model scale are not applied or inferred. A failed model
switch is reported and leaves the previous selection active. The preview lines
are generated while rendering and drawn in a large, clipped model panel in the
Simulation view. Its slow turntable rotation and manual 15-degree steps operate
on raw coordinates only. For display only, raw points are rotated in the first
two raw coordinates, then projected with `screenX = x - y` and
`screenY = z - (x + y) / 2`, then uniformly normalized to fit the preview
square before applying the user zoom around the panel center. This is a
visualization choice, not a claim about the game's axis convention or model
transform.

This is an asset-path and backend smoke test, not the final graphics
architecture. The bitmap/palette pair and DTS model are verified local-corpus
choices, not yet configurable selections or a full hangar UI. The app does not
render faithful DTS models, implement xBRZ, or evaluate SDL_GPU against
Vulkan. Those decisions remain open until transforms/material bindings and
target hardware can be tested.

The current prototype Hangar and Simulation drawing paths are isolated in
`src/ui/PrototypeViews.cpp`. `src/ui/PrototypeAssets.cpp` handles VFS
bitmap/palette texture loading, DTS preview preparation, and ownership of the
loaded prototype resource bundle; the underlying parsers remain in the
SDL-independent `es2_core` library.
`src/ui/PrototypeRuntime.cpp` owns prototype input handling, state transitions,
and fixed-step simulation updates. `src/core/RuntimeAssetSetup.cpp` owns
candidate search, VOL mounting, and the prototype's required-resource gate.
`src/main.cpp` coordinates configuration, SDL startup, asset-bundle loading,
and frame rendering. These are module boundaries for ongoing cleanup, not
evidence that the final UI or render architecture is complete.
