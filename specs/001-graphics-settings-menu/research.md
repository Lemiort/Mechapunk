# Phase 0 Research: Graphics Settings Menu

**Date**: 2026-12-23 | **Spec**: [spec.md](./spec.md) | **Plan**: [plan.md](./plan.md)

Every unknown from the plan's Technical Context is resolved here. All findings
were verified against the code in this repository on 2026-12-23 (NEE at
`bd50f8b`, checked out in `external/NEE`).

## R1. Where the engine's settings API lives and what it does

**Decision**: Use NEE's `RenderSettings.hpp` API as the single settings surface.

- `RenderSettings` aggregates exactly the five knobs the menu exposes:
  `ShadowSettings shadows` (`resolution` default 4096, `pointResolution`
  default 1024 - `ShadowMapFBO`/`CubeShadowMapFBO` defaults),
  `ScreenSpaceReflectionSettings reflections`, `BloomSettings bloom`,
  `ToneMapping toneMapping`.
- `ApplyRenderSettings(settings, deferred, forward, postProcess)` pushes all of
  them: shadows to both pipelines, reflections to the deferred pipeline, bloom
  and tone mapping to post-processing. Comment in the header: "Takes effect
  from the next frame" - satisfies FR-004/SC-002 without any game-side
  scheduling.
- `LoadRenderSettings(path, defaults)`: missing file -> `nullopt` silently;
  malformed file -> `spdlog::warn("Cannot read render settings ...")` then
  `nullopt`; unknown keys tolerated (`glz::opts{.error_on_unknown_keys =
  false}`); keys the file leaves out keep the default's value (the read starts
  from `defaults`). This single behaviour covers FR-007 (missing -> defaults),
  FR-008 (malformed -> defaults + logged; the engine already logs, so the game
  adds no duplicate warning) and FR-009 (unknown entries ignored).
- `SaveRenderSettings(settings, path)`: prettified JSON via glaze; logs a
  warning and returns false when unwritable.
- `ToneMapOperator` serialises by name ("None"/"Reinhard"/"Aces") - the file
  stays human-readable.

**Rationale**: The API is exactly the feature's shape, already merged on NEE
master (`bd50f8b`), and NEE changes only via user-merged PRs - so the game must
build on it, not extend it.

**Alternatives considered**: A game-owned settings struct with its own JSON
code - rejected: duplicates the engine's file format, diverges on upgrade, and
buys nothing.

## R2. The engine update itself

**Decision**: Bump the submodule pointer `7967ec5 -> bd50f8b` (already checked
out, clean tree; `bd50f8b` was the tip of `origin/master` when investigated -
re-verify with `git fetch` at implementation time and bump to the tip if it
moved). Commit the pointer alone; do not stage the untracked
`scripts/__pycache__/` files.

**Rationale**: `bd50f8b` carries the SSR quality fixes (edge-accurate hits,
`CrossesSurface`, sky mirrors, stripe removal), the `ShadowSettings` runtime
API and the `RenderSettings` API this feature needs. Verified compatible:
full build green and 541/541 quick tests pass against this checkout.

**Alternatives considered**: Waiting for a newer NEE merge - rejected: nothing
newer exists, and the user's tested SSR numbers come from this revision.

## R3. SSR starting values (the user's test results)

**Decision**: The shipped defaults become the user's tested starting values:
`reflections = {.enabled = true, .maxSteps = 128, .maxDistance = 1000.0F,
.thickness = 0.05F, .stepScale = 12.0F}` (roughness gate stays at the engine's
0.45/0.75). `app/GameRenderer.cpp`'s boot-time `SetScreenSpaceReflections`
(today `{64, 80.0F, 2.0F}`) is retuned to these, its stale comment rewritten
(it still explains the old 80 m reach and 64-step cap), and the REQ-202 entry
in `docs/requirements/rendering-and-weather.md` revised - its "80 m, 128 steps"
text is already out of sync with the code.

**Rationale**: The user's mirror-street table (1024x1024, 128 steps) shows the
old 10 m default reflects almost nothing beyond ~100 m, while a long reach at
12-pixel stepping reflects 800 m towers at 100% with no false reflections.
`maxDistance` is the lever that matters; `stepScale` trades thin-object
capture (lampposts, wires, railings can be missed at 12 px) against coverage.
The shader's compile-time cap `kMaxSteps = 128` bounds `maxSteps` - the menu's
step-count control caps at 128.

**Alternatives considered**: Keeping 64/80 m as shipped defaults - rejected:
contradicts the user's test table and the spec's assumption of tested starting
values.

## R4. Where settings are stored and when

**Decision**: `render-settings.json` under `UserDataDirectory()`, via a new
`DefaultRenderSettingsPath()` in `app/UserData.hpp` beside `DefaultSavePath()`
and `LogFilePath()`. Stored on every change (menu edit, slider move, reset) -
not at exit, not behind a button.

**Rationale**: The user data directory is where the game already keeps player
files (task AJ): the save, the log, the UI inis. The NEE demo uses the same
file name, so the formats interoperate if a tester ever copies one. The file is
~1 KB; store-on-change is crash-proof, needs no exit-path wiring in two hosts
(the game and the main menu), and trivially satisfies US2 ("stored at a normal
quit") and SC-003. FR-005's "as UI settings do today" is the directory, which
is exactly what this is.

**Alternatives considered**: Store at clean exit (an exit path in `Game::Run`
and `MainMenu::Run`, loses changes on a crash); an explicit Save button (the
NEE demo's pattern - extra interaction the spec's SC-001 budget does not want);
ImGui's ini file (wrong tool: window layout, not game settings). Rejected for
those reasons.

## R5. Corruption, missing file and unknown entries need no game-side code

**Decision**: Rely on the engine's `LoadRenderSettings` behaviour (R1):
missing -> silent defaults; malformed -> logged warning + defaults; unknown
keys -> ignored. The game only picks `value_or(GameDefaultRenderSettings())`.

**Rationale**: Verified in `external/NEE/src/RenderSettings.cpp`. FR-008's
"record the trouble in the game's log" is satisfied by the engine's own
`spdlog::warn` - the game must not double-log. The tests cover all three paths
through the engine's functions (round-trip, unknown-key file, missing file).

**Alternatives considered**: Distinguishing missing from malformed in the game
by `std::filesystem::exists` - rejected as redundant: the engine's log already
speaks only for the malformed case, which is precisely FR-008's requirement.

## R6. Who owns the settings value, and how it reaches the renderer

**Decision**: `GraphicsSettings` (new class) owns the current `RenderSettings`
value. `GameRenderer` gains one passthrough: `SetRenderSettings(const
RenderSettings&)` calling NEE's `ApplyRenderSettings` on its three pipelines
(it owns all three privately). After this feature the settings menu is the
only writer: the tone mapping and bloom sliders move out of the City panel's
"Display" header into the menu (the header keeps the draw statistics), so there
is one source per control and no drift.

**Rationale**: `ApplyRenderSettings` needs `DeferredPipeline&`,
`ForwardPipeline&` and `PostProcess&` - all private to `GameRenderer`
(`GameRenderer.hpp` lines 229-248). A passthrough keeps NEE types out of the
UI layer's way; the existing `SetToneMapping`/`SetBloom` accessors stay for
other callers. This mirrors the NEE demo's `CurrentRenderSettings()` gather
shape, inverted: the game holds the value, the renderer applies it.

**Alternatives considered**: UI calling the pipelines directly - rejected:
pipelines are private, and leaking them widens the module. Renderer-as-source-
of-truth with the menu reading `GetRenderSettings()` each frame - rejected:
the main menu has no renderer at all (R7), so the owning-value shape is the
one that works in both hosts.

## R7. The main menu has no renderer - edit and store only

**Decision**: `MainMenu` (splash art + ImGui overlay; `MainMenu.hpp`) owns a
`GraphicsSettings` instance initialised from the stored file, with no apply
callback. Changes there store and take effect when the game session starts:
the `Game` constructor loads the same file and applies it through the renderer
after the GL steps. Quitting from the menu without starting a city keeps the
stored change (US3 scenario 3).

**Rationale**: Verified in `app/main.cpp` (lines 116-137): a bare launch runs
`MainMenu::Run()` first, then constructs `Game` only if the player proceeds.
The spec's assumption covers exactly this: "changes made there are stored and
take effect when the game session starts". Both hosts load from the same file
at start, so they cannot disagree.

**Alternatives considered**: Booting a preview renderer behind the menu -
rejected: scope creep, and the spec does not ask for it.

## R8. What the menu exposes (clarification Q1 answer B) and the control ranges

**Decision**: Four sections.
- **Screen-space reflections**: Enabled checkbox; Reach `maxDistance` slider
  10..5000 m (default 1000); Step size `stepScale` slider 1..32 px (default
  12); Step count `maxSteps` slider 8..128 (default 128, the shader's
  `kMaxSteps` cap). Thickness (0.05) and the roughness band (0.45/0.75) stay
  hidden at their tuned defaults.
- **Shadows**: Resolution combo {512, 1024, 2048, 4096} (default 4096);
  point resolution derived as `resolution / 4` - the NEE demo's pattern
  (`DrawShadowControls`), one control instead of two.
- **Bloom**: Strength 0..0.5, Threshold 0..4, Radius 0.5..3 - the exact ranges
  the current Display sliders use (`GamePanels.cpp` lines 276-285; default
  strength 0.4 = today's `kBloomStrength`).
- **Tone mapping**: Operator combo {None (clamp), Reinhard, ACES} (default
  ACES) + Exposure -4..+4 EV (default 0.0 = today's `kExposure`) - the exact
  controls the Display header has today.
- A **Reset to defaults** button restores `GameDefaultRenderSettings()` and
  stores (FR-010, SC-006).

Every control shows its current value (FR-003) and clamps to its range
(FR-011): ImGui sliders clamp by their bounds, and the pure header's clamp
helpers enforce the same bounds on anything that bypasses a widget (loaded
values are clamped once at load - a hand-edited file cannot install an
out-of-range value).

**Rationale**: Q1 answer B ("reach + quality"); the ranges either come from
the user's tested values, the engine's limits, or the controls already
shipping today - no invented numbers.

**Alternatives considered**: Exposing thickness/roughness (Q1 option C) -
rejected: the user's tests showed little or no difference.

## R9. High-resolution behaviour (clarification Q2 answer A)

**Decision**: No auto-adaptation. At 1440p/4K the player raises the step
setting or step count via the menu; the menu's reflection section carries a
short explanatory line about the trade-off (steps are pixels; the shader stops
at 128). No code scales `stepScale` with resolution.

**Rationale**: Q2 answer A. Auto-scaling would make the exposed step setting
mean different things at different resolutions and complicate menu behaviour
and tests.

## R10. Entry points

**Decision**: (a) City panel: a "Graphics..." button beside the existing
"Statistics" button in `app/GamePanels.cpp`, toggling the window; (b) key F2
in `Game::Key` (`app/GameWindow.cpp`) - F2 is free (taken: Esc, E/Q/Page,
Space, 1-5, F, T, F5, F12, N); the City panel's Controls bullet list gains
"F2: graphics settings"; (c) Main Menu: a "Graphics" button in the
`MainMenu::DrawFrame` column beside Continue/New Game/Quit
(`app/MainMenu.cpp`). Both paths reach the settings in at most two interactions
(SC-001).

**Rationale**: The "City (pause) menu" is the City panel - the game's
in-window UI; there is no separate pause screen (Space pauses in place). F2
follows the existing single-key toggles (T: statistics).

**Alternatives considered**: A dedicated pause overlay - rejected: the spec
means the in-game menu surface, and building a new pause state is scope creep.

## R11. Module layout and testability

**Decision**: New files `app/GraphicsSettings.hpp` (pure parts header-inline:
`GameDefaultRenderSettings()`, range/clamp helpers, `LoadGraphicsSettings()`/
`StoreGraphicsSettings()` helpers, class declaration) and
`app/GraphicsSettings.cpp` (the ImGui window), plus
`tests/GraphicsSettingsTests.cpp`. Registered as a new module
`"graphics-settings"` in `scripts/context_budget.py`; `docs/MODULES.md`
regenerated. `GraphicsSettings.cpp` joins only the `mechapunk` executable in
the root `CMakeLists.txt` (the ImGui window needs the game's UI layer); the
test target needs no new link - `layout_tests` already links `mechapunk_layout`
and `nee::nee`, and the pure header only needs NEE's `RenderSettings.hpp`.
`GraphicsSettingsTests.cpp` joins `layout_tests` in `tests/CMakeLists.txt`.
The `mechapunk-buildings` (lab) target compiles `GameRenderer.cpp` but needs
no change: the new passthrough is a member of the existing class.

**Rationale**: The `MainMenu.hpp`/`MenuTests.cpp` pattern - pure parts
readable by any test, window bodies only in the executable - and the
constitution's "a new feature with its own data gets its own files" (Gate 2,
Principle V). File sizes stay far under the 10k/25k budgets.

**Alternatives considered**: Growing `GamePanels.cpp` with the menu - rejected:
it is already large, and the menu must be reachable from the main menu, which
`GamePanels.cpp` does not serve.

## R12. Registry, docs and traceability work

**Decision**: New feature file `docs/requirements/graphics-settings.md` with
three open-step entries: REQ-264 (stored settings: path, defaults, load at
start, store on change), REQ-265 (the in-game menu: entry points, controls,
reset), REQ-266 (the main menu entry). `docs/REQUIREMENTS.md`: header sentence
range extended to REQ-266, a Features-table row, three rows in the Open table.
REQ-202's text revised (R3). `docs/DECISIONS.md`: one decision entry for the
menu (what it exposes, the file, store-on-change, no auto-adapt).
`docs/TRACE_REPORT.md` regenerated (`python scripts/trace_report.py`) in the
same commits as REQ-tag changes (ctest `TraceReport` enforces).
`docs/PLAYER_README.md`: the Display-section mention (exposure/tone mapping/
bloom) updated to point at the Graphics Settings menu. `graphify-out/`
refreshed for changed files (Gate 1). Code and tests carry `// REQ-264..266`
tags (Gate 3).

**Rationale**: The registry is the sole source of requirements (Gate 3);
numbers are final and continue from REQ-263; one REQ per unfinished step.
A separate feature file matches the per-scope file layout - the settings menu
is a distinct scope from UI/chronicle or shell/updater.

**Alternatives considered**: Extending `ui-and-chronicle.md` or
`shell-and-updater.md` - rejected: neither scope covers player render settings;
a new file keeps the index honest.

## R13. Verification tier

**Decision**: Build + `ctest -LE functional` + `python scripts/context_budget.py`
per change (guide section 2: view and UI work needs build and ctest only).
Determinism spot check (optional, cheap): the quick sim run
`build/build/Release/mechapunk-sim.exe --seed 1 --robots 2000 --days 6 --quiet`
before and after the change, output identical - insurance for FR-012 even
though no sim code is touched. In-game verification (menu feel, reflection
look, frame rate) is the user's, in the game; agents never drive the window.

**Rationale**: The constitution's check-fits-the-change rule; FR-012 is
architecturally guaranteed (nothing reaches the sim), so the run is optional
confirmation, not a gate.

**Alternatives considered**: Full functional suite (seeds 1-20) - rejected: no
generation or growth code changes; some of those tests fail today as known
gaps (ROADMAP.md).
