# AH. The boot loads through NEE's AsyncAssetLoader

Status: done 2026-12-19; user to check the boot in the game: the screen now
turns through the world load and the asset loads, then the renderer's GL
steps one per frame under it with their labels, then "Preparing the game ..."
until the first frame, and the city appears when they are done. Build and
ctest (490) pass. Save version unchanged: 83.

NEE's async loading is merged and in the pinned submodule: the
`AsyncAssetLoader` (Enqueue, Poll, GetStatus, Cancel - workers do pure CPU
work, Poll delivers on the main thread), `DecodeImage` with
`Texture2D(DecodedImage)` (decode on a worker, upload on the context thread)
and `LoadModelData` with `Mesh(material, ModelData)` (import on a worker,
VAO and buffer setup on the render thread). The NEE demo's `BootScene`
(`external/NEE/app/main.cpp`, design in `external/NEE/docs/async-loading-plan.md`)
is the reference shape: enqueue every CPU task, poll once per frame under the
boot screen, run the main-thread GL steps one per frame with a label each, a
required asset's failure ends the boot and an optional one degrades with a
warning.

Mechapunk's boot does none of this yet. `LoadWorldOnScreen` (task AC)
backgrounds only the simulated world; when it returns, the screen is gone and
the `Game` constructor - behind the frozen "Preparing the game ..." frame -
decodes some 49 textures (the 7 surfaces, the flat normal, 8 patterns x 3
maps, the 16 posters, the interiors atlas), compiles some 14 shaders, imports
the 3 primitive models, and then the `CityView` imports every kit ornament,
robot part, metro infrastructure and train model from disk on the main
thread.

## Design

- One `AsyncAssetLoader` per boot, owned by `LoadWorldOnScreen`. Its CPU
  tasks run on the loader's workers (at most 4) *beside* the AC world worker:
  asset import and city generation are independent, so they overlap instead
  of following each other. The `BootAssets` is declared before the loader, so
  the workers are joined before the payloads they write are destroyed.
- `EnqueueBootAssets` fills the `BootAssets`: decoded images by role and
  `ModelData` by path. The onDone callbacks only store the payload or note a
  failure - the GL uploads happen later on the main thread, when the renderer
  consumes the data (AH3) or in a labelled GL step under the screen (AH6).
- The failure policy keeps today's behaviour. Required - the 7 surface
  textures, the flat normal and the 3 primitive models: a failure ends the
  boot as today, rethrown so main logs it and exits. Optional - the patterns,
  posters, interiors atlas and the kit/part/infra/train meshes: warn per file
  and degrade as today. One difference: a missing pattern map leaves just
  that pattern plain, where today's single try/catch switches every pattern
  off.
- The loading screen keeps its one-overlay rule (task AB): `Show` stays the
  only drawer. The loop shows the world worker's step while it runs, then the
  loader's progress (done over total), then each GL step's label (AH6), and
  "Preparing the game ..." last, as in AC.
- `mechapunk-buildings` compiles the renderer and the lab without a boot: the
  `GameRenderer` and the `CityView` mesh loaders keep their synchronous paths
  and take the prepared data as an optional pointer, nullptr loading exactly
  as today.
- No simulation code changes: seeds and generation are untouched and no state
  is saved differently - the version stays 83. The checks are the build and
  ctest; the user looks at the boot in the game.
- Out of scope: moving the `CityView`'s massing computation off the main
  thread (task AC's decision stands - it builds GL meshes), async UI fonts
  (milliseconds), and `Cancel` or a re-pick (there is no menu to re-pick
  from).

### - [x] AH1. BootAssets: the CPU half of the boot's loads (boot-assets, new) [REQ-219] [REQ-220] [REQ-221]
**Depends on:** nothing. **Save change:** no.
**Open:** `app/BootAssets.hpp`, `app/BootAssets.cpp` (new),
`scripts/context_budget.py`, `docs/MODULES.md`.
**Do:**
1. `struct BootAssets`: the decoded images by role - the 7 surface textures
   (`textures/mp_*.png`), the flat normal, the 8 pattern sets (the
   `kPatternFiles` stems; the meters and hues stay with the renderer's table)
   and the 16 posters (`textures/ads/`, `SignAdName`) - plus the `ModelData`
   of the 3 primitives (cube, normal_plane, normal_geosphere) by path, and
   the list of what failed, for the log. The path constants move here from
   the renderer.
2. `EnqueueBootAssets(AsyncAssetLoader&, BootAssets&)`: one texture task per
   image through `DecodeImage`, throwing when the file cannot be decoded like
   the NEE demo's task does, and one model task per primitive through
   `LoadModelData`; each onDone stores the payload, or notes the failure and
   warns for an optional file. A required file's failure reaches the boot as
   one.
3. The module joins `scripts/context_budget.py` and `docs/MODULES.md`.
**Tests:** none - window code; the build is the check.
**Check:** build, ctest, `python scripts/context_budget.py`.

### - [x] AH2. The renderer consumes what the boot prepared (rendering) [REQ-222]
**Depends on:** AH1. **Save change:** no.
**Open:** `app/GameRenderer.hpp`, `app/GameRenderer.cpp`.
**Do:**
1. The constructor takes `const BootAssets* prepared = nullptr`: with the
   prepared data it builds the textures as `Texture2D(DecodedImage)` and the
   primitives as `Mesh(material, ModelData)`; without it (the lab, and the
   game until AH3 wires it) every load stays exactly as today.
2. `LoadPatterns`, `LoadSignAds` and the `InteriorWindowLook` take the
   decoded images the same way: a required image that is missing throws as
   today's `LoadTexture` does, an optional one warns and degrades as today.
**Tests:** none - window code.
**Check:** build, ctest.

### - [x] AH3. The loader runs beside the world worker (startup, ui) [REQ-219] [REQ-220] [REQ-225]
**Depends on:** AH1, AH2. **Save change:** no.
**Open:** `app/Startup.hpp`, `app/Startup.cpp`, `app/main.cpp`,
`app/Game.hpp`, `app/GameWindow.cpp`.
**Do:**
1. `LoadWorldOnScreen` declares the `BootAssets` then the `AsyncAssetLoader`,
   enqueues the boot assets and starts the AC world worker as today; the show
   loop polls the loader each pass and is done when the world is done and
   `GetStatus().done == GetStatus().total`. The status shows the world
   worker's step while it runs, then the loader's done over total.
2. It returns a `BootResult { sim::World world; BootAssets assets; }`;
   `RunGame` hands it to the `Game`, whose constructor takes it and keeps the
   assets - declared before the renderer, whose address the renderer's
   constructor needs - and gives the renderer their address. A required
   failure is rethrown as today: main logs it and exits.
**Tests:** none - window code.
**Check:** build, ctest; the user looks at the boot in the game.

### - [x] AH4. The city's meshes consume the prepared models (boot-assets, view-*) [REQ-223]
**Depends on:** AH3. **Save change:** no.
**Open:** `app/BootAssets.hpp`, `app/BootAssets.cpp` (the lists),
`app/CityView.hpp`, `app/CityMassing.cpp`, `app/CityStatic.cpp`,
`app/CityTrains.cpp`, `app/CityInteriors.cpp`, `app/ModelSet.hpp`.
**Do:**
1. `EnqueueBootAssets` grows the city's models: every ornament (`kOrnaments`,
   `OrnamentName`) with its `_accent` and `_soft` variants when the file
   exists - the check moves to the enqueue, where today's load does it - the
   robot parts (`kPartMeshes`), the metro infrastructure (`InfraPieceName`)
   and the train pieces (`kTrainPieces`).
2. The `CityView` constructor takes the prepared models as an optional
   pointer (nullptr - the lab - loads as today); `LoadKitMeshes`,
   `ModelSet::Load` and `LoadTrainMeshes` build `Mesh(material, ModelData)`
   from the store and fall back to the synchronous import for a piece the
   store lacks, warning and degrading exactly as today.
**Tests:** none - window code; `FigureTests` covers the `ModelSet` change.
**Check:** build, ctest; the user looks at the city in the game.

### - [x] AH5. The renderer's GL work as labelled steps (rendering) [REQ-224]
**Depends on:** AH2. **Save change:** no.
**Open:** `app/GameRenderer.hpp`, `app/GameRenderer.cpp`.
**Do:**
1. Following the NEE demo's `BootGlStep`: the `GameRenderer` gains an empty
   construction and a `GlSteps()` list - a label plus a run lambda - covering
   the shaders and pipelines, the texture uploads and materials, and the
   primitive meshes; a step that throws is a required failure like the demo's.
2. Both constructor paths stay: with prepared data the steps consume the
   store, without it they load synchronously; the lab and the game run all
   steps in order, as today. The renderer gains a move constructor so the
   boot can hand a finished one to the `Game` (AH6).
**Tests:** none - window code.
**Check:** build, ctest.

### - [x] AH6. The screen stays up through the GL steps (startup, ui) [REQ-224] [REQ-225]
**Depends on:** AH3, AH4, AH5. **Save change:** no.
**Open:** `app/Startup.hpp`, `app/Startup.cpp`, `app/Game.hpp`,
`app/GameWindow.cpp`.
**Do:**
1. The boot loop runs one GL step per frame after its poll, as the demo does,
   showing its label; a step that throws ends the boot as a required failure.
   The loop is done when the world is done, the loader is done and the steps
   are spent; it then returns the finished `GameRenderer` in the `BootResult`.
2. The `Game` constructor takes the finished renderer, moved into `renderer_`,
   instead of building it; the city, the camera and the rain are made from it
   as today, under the last "Preparing the game ..." frame - the massing
   stays on the main thread, as the design's out-of-scope says.
**Tests:** none - window code.
**Check:** build, ctest; the user looks at the boot in the game: the screen
turns through the asset loads and the GL steps, and the city appears when
they are done.