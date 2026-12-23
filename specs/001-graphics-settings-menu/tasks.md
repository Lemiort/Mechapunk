---
description: "Task list for the Graphics Settings Menu feature"
---

# Tasks: Graphics Settings Menu

**Input**: Design documents from `specs/001-graphics-settings-menu/`

**Prerequisites**: plan.md, spec.md (required), research.md, data-model.md, contracts/, quickstart.md

**Tests**: The spec's success criteria are verified through the project's mandatory
gates (constitution Gate 4) and the design documents (data-model.md "Testable pure
surface", quickstart.md section A), so unit-test tasks are included. In-game checks
(quickstart sections D-F) are the user's - agents never drive the window.

**Organization**: Tasks are grouped by user story. Setup + Foundational carry the
shared pieces (engine pointer, defaults, pure API, renderer passthrough, registry
entries); each story adds its own slice and stays independently testable.

**Repo rules that shape every task**: commit game work straight to `master`, one
commit per step, `git pull` before starting and before pushing; code and tests carry
`// REQ-XXX` tags; every commit that changes REQ-tagged files regenerates
`docs/TRACE_REPORT.md` (`python scripts/trace_report.py`) - ctest's TraceReport check
enforces it; `python scripts/context_budget.py` must pass (Gate 2).

## Format: `[ID] [P?] [Story] Description`

- **[P]**: Can run in parallel (different files, no dependencies on incomplete tasks)
- **[Story]**: Which user story this task belongs to (US1-US4 from spec.md)
- Exact file paths in descriptions; paths are repository-root relative

## Path Conventions

Single C++ project at the repository root: `app/` (game + UI), `tests/` (GoogleTest),
`docs/` (registry + decisions), `scripts/`, `external/NEE/` (submodule, pointer only -
never edited here). Build tree: `build/build/Release`.

## Phase 1: Setup (Shared Infrastructure)

**Purpose**: Confirm the engine revision this feature rides on before any code change.

- [X] T001 Verify the NEE submodule state: `git -C external/NEE fetch`, confirm the checked-out `bd50f8b` is still the tip of `origin/master` (if a newer revision was merged, target that instead and note it in the commit message); confirm `external/NEE`'s tree is clean; never stage the untracked `scripts/__pycache__/` files
- [X] T002 Commit the submodule pointer bump on `master`: `git add external/NEE` only (pointer `7967ec5` -> the verified revision), commit (message names the SSR improvements + RenderSettings API), push; verify `git submodule status external/NEE` shows no `+` prefix afterwards

**Checkpoint**: The game builds against the updated engine (baseline verified: full build green, 541/541 quick tests pass at `bd50f8b`).

---

## Phase 2: Foundational (Blocking Prerequisites)

**Purpose**: The shared pieces every user story builds on. **CRITICAL**: no user story
work begins before this phase is complete.

- [X] T003 [P] Retune the boot-time SSR settings in `app/GameRenderer.cpp` (the `SetScreenSpaceReflections` call around lines 323-334) to the shipped defaults: the `reflections` row of data-model.md entity 1 (Graphics setting) - task-specific addition: boot sets the hidden constants too (`thickness` 0.05, roughness gate left at the engine's 0.45/0.75); rewrite the stale comment above it (it still explains the old 80 m reach and 64-step cap; new text per research.md R3: reach = how far buildings mirror, pixel steps grow with distance, thin objects can be missed at 12 px, high resolutions need a larger step setting - the menu exposes it); keep the `// REQ-202` tag
- [X] T004 Revise the REQ-202 entry in `docs/requirements/rendering-and-weather.md` (its "80 m, 128 steps" text is out of sync with the code) to the new SSR defaults and the improved engine, refresh its pending-checks line; regenerate `docs/TRACE_REPORT.md` (`python scripts/trace_report.py`) in the same commit as T003 [depends T003]
- [X] T005 [P] Create the registry home for this feature: `docs/requirements/graphics-settings.md` with three open-step entries REQ-264 (stored settings: path, defaults, load at start, store on change), REQ-265 (the in-game menu: entry points, controls, reset), REQ-266 (the main menu entry), each carrying its work instructions in the registry's entry format; update `docs/REQUIREMENTS.md` - header sentence range to REQ-242..REQ-266, a Features-table row for the new file, three rows in the Open table; regenerate `docs/TRACE_REPORT.md`
- [X] T006 [P] Add `DefaultRenderSettingsPath()` to `app/UserData.hpp` beside `DefaultSavePath()`/`LogFilePath()`: `UserDataDirectory() / "render-settings.json"` per contracts/render-settings-file.md Location, with a `// REQ-264` comment; add a matching case to `tests/UserDataTests.cpp` following the existing pattern
- [X] T007 [P] Create `app/GraphicsSettings.hpp` - pure parts header-inline in the `MainMenu.hpp` style, `// REQ-264` tag: `GameDefaultRenderSettings()` returning the data-model.md entity 2 collection (values = entity 1's default column; task-specific: bloom strength 0.4 and tone mapping ACES/0.0 match today's `app/GameRenderer.cpp` boot values, threshold/radius/softKnee keep the engine defaults); clamp helpers bounding each numeric range of data-model.md entity 1; `LoadGraphicsSettings()`/`StoreGraphicsSettings(settings)` wrapping NEE's `LoadRenderSettings`/`SaveRenderSettings` with `DefaultRenderSettingsPath()` and the defaults fallback; the `GraphicsSettings` class declaration (holds the current `RenderSettings`; `Draw` takes the open flag and an apply callback)
- [X] T008 Add the `SetRenderSettings(const RenderSettings&)` passthrough to `app/GameRenderer.hpp` and `app/GameRenderer.cpp`: calls NEE's `ApplyRenderSettings` on the renderer's three pipelines (all owned privately - `GameRenderer.hpp` lines 229-248), include `RenderSettings.hpp`, `// REQ-265` tag; same file as T003 but a different region - separate commit, after T003 [depends T003]

**Checkpoint**: Foundation ready - engine updated, defaults/clamps/load-save/passthrough exist, registry entries carry the REQ ids the later tasks tag.

---

## Phase 3: User Story 1 - Adjust graphics while the city runs (Priority: P1) 🎯 MVP

**Goal**: The player opens the Graphics Settings from the in-game City panel (or F2),
changes a setting in each exposed group, and the running city responds within a
second - no reload, no restart (FR-001..FR-004, SC-001, SC-002).

**Independent Test**: Start a city, open the graphics settings from the City menu,
change one setting in each exposed group, and watch the rendered city respond.
No restart, no reload. (quickstart.md section D.)

### Tests for User Story 1

- [X] T009 [P] [US1] Create `tests/GraphicsSettingsTests.cpp` (layout_tests pattern, `tests/MenuTests.cpp` precedent - pure parts only, no window; add the file to the `layout_tests` target in `tests/CMakeLists.txt`): `GameDefaultRenderSettings()` equals data-model.md entity 1's default column and entity 2's collection; each clamp helper bounds its data-model.md entity 1 range (at, below, above); `// REQ-264`/`// REQ-265` tags. Must fail against a bare header first (TDD note) [depends T007]

### Implementation for User Story 1

- [X] T010 [US1] Create `app/GraphicsSettings.cpp` - the ImGui window per contracts/graphics-settings-menu.md Window layout: `theme::BeginPanel`/`EndPanel` ("Graphics Settings"), four sections - Screen-space reflections (Enabled checkbox, Reach, Step size, Step count sliders plus the explanatory line about pixel steps and the 128-step cap per research.md R9), Shadows (resolution combo; point resolution derived as `resolution / 4` - task-specific: derived, not a direct control), Bloom, Tone mapping - controls bound to the held `RenderSettings` with the ranges of data-model.md entity 1 (Graphics setting, all 11 exposed rows; cited, not restated); every change calls the apply callback; unique ImGui ids (`##` suffixes per the guide's pitfall note); no persistence yet (US2 adds it), no reset button yet (US4 adds it); `// REQ-265` tag [depends T007]
- [X] T011 [US1] Add `app/GraphicsSettings.cpp` to the `mechapunk` executable's source list in the root `CMakeLists.txt` (beside `app/GameRenderer.cpp`, around line 88); the `mechapunk-buildings` (lab) target needs no change - the passthrough is a member of the existing class (research.md R11) [depends T010]
- [X] T012 [US1] Wire the Game host: `app/Game.hpp` gains a `GraphicsSettings` member (constructed with `GameDefaultRenderSettings()` - US2 switches it to the loaded value) and a `graphicsSettingsOpen_` flag; `app/GameWindow.cpp` constructs the member, applies the settings once to the renderer after the GL steps, draws the window in the frame loop when open with an apply callback into `renderer_.SetRenderSettings`; `// REQ-265` tag [depends T007, T008, T010]
- [X] T013 [US1] `app/GamePanels.cpp`: add a "Graphics..." button beside the existing "Statistics" button toggling `graphicsSettingsOpen_`; move the tone mapping and bloom controls out of the "Display" collapsing header (lines ~260-285) into the menu's home - the Display header keeps only the draw statistics; add "F2: graphics settings" to the Controls bullet list; `// REQ-265` tag [depends T012]
- [X] T014 [US1] `app/GameWindow.cpp` `Key()`: F2 toggles `graphicsSettingsOpen_` (F2 is free - taken keys: Esc, E/Q/Page, Space, 1-5, F, T, F5, F12, N; research.md R10); same file as T012 - separate commit after it [depends T012]
- [X] T015 [US1] Register the module: add `"graphics-settings": ["app/GraphicsSettings.hpp", "app/GraphicsSettings.cpp", "tests/GraphicsSettingsTests.cpp"]` to `MODULES` in `scripts/context_budget.py`; regenerate `docs/MODULES.md` (`python scripts/context_budget.py --markdown`); run `python scripts/context_budget.py` - exit 0, no PROBLEM lines (Gate 2) [depends T007, T009, T010]

**Checkpoint**: US1 fully functional and testable independently - quickstart section D passes; build + ctest + context_budget green.

---

## Phase 4: User Story 2 - Graphics preferences survive a restart (Priority: P1)

**Goal**: Changes are stored on every change and loaded at startup, so every setting
changed in a session is in effect from the first frame after relaunch; a missing file
starts with defaults (FR-005, FR-007, FR-011, FR-013, SC-003).

**Independent Test**: Change settings, quit the game normally, launch it again,
continue the city, and verify every changed setting is still in effect from the
first rendered frame. (quickstart.md section E, steps 1-2.)

- [x] T016 [P] [US2] Extend `tests/GraphicsSettingsTests.cpp`: persistence tests through a temp file path - `SaveRenderSettings` -> `LoadRenderSettings` round-trip preserves the entity 1 values; a partial file keeps the defaults for missing keys; a missing file yields `nullopt` (the `LoadGraphicsSettings` fallback); `// REQ-264` tag [depends T009]
- [x] T017 [P] [US2] `app/GraphicsSettings.cpp`: store on every change - after each control edit call `StoreGraphicsSettings` per contracts/render-settings-file.md Write rules (store-on-change; a write failure logs engine-side and the session keeps running with the in-memory value); `// REQ-264` tag [depends T010]
- [x] T018 [P] [US2] `app/GameWindow.cpp`: the Game constructor initialises its `GraphicsSettings` member from `LoadGraphicsSettings()` (defaults fallback; the engine logs a malformed file engine-side - the game does not double-log, contracts/render-settings-file.md Read rules) instead of the bare defaults, and keeps applying it to the renderer after the GL steps as in US1; `// REQ-264` tag [depends T012]

**Checkpoint**: US1 + US2 both work - quickstart section E steps 1-2 pass; US2 was independently testable via the temp-path tests in T016.

---

## Phase 5: User Story 3 - Graphics settings from the Main Menu (Priority: P2)

**Goal**: Before any city loads, the player opens Graphics from the Main Menu, tunes
the look, and the changes are stored - they are in effect from the first rendered
frame of the session that follows, and survive quitting from the menu (FR-001,
FR-013; US3 scenarios 1-3).

**Independent Test**: Launch the game bare (Main Menu), open the graphics settings,
change a setting, start a city, and verify the change is in effect from the first
frame; also change one and Quit from the menu - still stored at the next start.
(quickstart.md section E, step 3.)

- [x] T019 [P] [US3] `app/MainMenu.hpp`: add a `GraphicsSettings` member and an open flag; include `GraphicsSettings.hpp` (the pure header needs no window - `layout_tests` links it via `mechapunk_layout` + `nee::nee`, research.md R11) [depends T007]
- [x] T020 [US3] `app/MainMenu.cpp` `DrawFrame()`: add a "Graphics" button to the button column (beside Continue/New Game/Quit); when open, draw the window from an instance initialised via `LoadGraphicsSettings()` with no apply callback - the menu has no renderer, changes store only (research.md R7); quitting from the menu keeps them; `// REQ-266` tag [depends T017, T019]

**Checkpoint**: All three UI stories functional - quickstart section E step 3 passes; FR-013 holds because the Game start load (US2) reads the same file.

---

## Phase 6: User Story 4 - Safe defaults, corruption-proof, and a reset (Priority: P2)

**Goal**: A missing, corrupted or foreign settings file never blocks play - defaults
apply and trouble reaches the log; Reset returns every setting to its default and
the defaults persist (FR-007..FR-011, SC-005, SC-006; US4 scenarios 1-4).

**Independent Test**: Delete or corrupt the settings file and confirm the game starts
with defaults; change settings, use Reset, and confirm the defaults return and
persist across a restart. (quickstart.md section E, steps 4-5.)

- [x] T021 [P] [US4] `app/GraphicsSettings.cpp`: add the footer "Reset to defaults" button - replaces the held value with `GameDefaultRenderSettings()`, applies it through the callback and stores it (FR-010); `// REQ-265` tag [depends T017]
- [x] T022 [P] [US4] `app/GraphicsSettings.hpp`: `LoadGraphicsSettings()` clamps the loaded value into the ranges of data-model.md entity 1 before returning (task-specific narrowing: the engine loads a hand-edited out-of-range file as-is - the clamp is the game helper's job, contracts/render-settings-file.md Read rules last row); `// REQ-264` tag [depends T007]
- [x] T023 [US4] Extend `tests/GraphicsSettingsTests.cpp`: a JSON file with unknown keys loads the known values and ignores the rest (FR-009); the clamp helper maps out-of-range values to their bounds; reset semantics return `GameDefaultRenderSettings()`; corruption logging is engine-side - verified in game via quickstart E5, not unit-tested; same file as T016 - commit after it [depends T016]

**Checkpoint**: All user stories independently functional - quickstart section E steps 4-5 pass.

---

## Phase 7: Polish & Cross-Cutting Concerns

**Purpose**: Docs sync and the verification gates that close the feature.

- [x] T024 [P] `docs/DECISIONS.md`: decision entry for the settings menu - what it exposes (entity 1 rows; thickness/roughness hidden), the file location, store-on-change, no high-res auto-adaptation, the Display-controls move - cross-referencing REQ-264..266
- [x] T025 [P] `docs/PLAYER_README.md`: update the Display-section mention (around line 59 - exposure/tone mapping/bloom) to point at the Graphics Settings menu and its entry points
- [x] T026 [P] Refresh `graphify-out/` for the changed and new files (Gate 1: incremental update; `docs/IMPLEMENTATION_GUIDE.md` section 8's table row for the open steps if the guide lists them)
- [ ] T027 Regenerate `docs/TRACE_REPORT.md` final and run quickstart.md sections A-C: `cmake --build build/build/Release`; `ctest --test-dir build/build/Release -j 8 -LE functional`; `python scripts/context_budget.py`; the registry grep; the optional determinism run `build/build/Release/mechapunk-sim.exe --seed 1 --robots 2000 --days 6 --quiet` (output unchanged - FR-012 insurance) [depends T001-T023]
- [ ] T028 Read-only review by the `reviewer` agent against the registry entries and the constitution (Gate 4), then tick the REQ-264..266 entries in `docs/requirements/graphics-settings.md` and `docs/REQUIREMENTS.md` in the commit that finishes each step; hand the user quickstart sections D-F to run in the game [depends T027]

**Checkpoint**: Feature complete; every Verification Gate condition holds before any entry is ticked.

---

## Dependencies & Execution Order

### Phase Dependencies

- **Setup (Phase 1)**: No dependencies - start immediately (T001 -> T002).
- **Foundational (Phase 2)**: Depends on Setup (the engine pointer) - BLOCKS all user stories.
- **US1 (Phase 3)**: After Foundational. MVP.
- **US2 (Phase 4)**: After Foundational; integrates with US1's window/host (T017, T018 depend on T010, T012) but its tests (T016) are independent.
- **US3 (Phase 5)**: After Foundational; needs US2's store-on-change (T017) so menu changes persist.
- **US4 (Phase 6)**: After Foundational; needs US2's window (T017) and tests file (T016).
- **Polish (Phase 7)**: After all stories.

### Within Each Story

- Test tasks first where the slice is testable pure code (T009 before T010; T016 before the US4 extensions land).
- Same-file tasks are ordered, never parallel: T003 -> T008 (GameRenderer.cpp), T012 -> T013/T014 (Game host files), T010 -> T011 (cpp before its CMake entry), T016 -> T023 (tests file), T017 -> T021 (window file).
- One commit per task group on `master`; every commit: build + ctest + context_budget + TRACE_REPORT regen when tags changed.

### Parallel Opportunities

- Foundational: T003, T005, T006, T007 touch different files - parallel (T004 rides T003's commit; T008 follows T003).
- US1: T009 (tests) parallel with T010 (window cpp); T011, T015 follow.
- US2: T016, T017, T018 are three different files - all parallel once US1 landed.
- US3: T019 parallel with US4's T021/T022 work (different files).
- Polish: T024, T025, T026 parallel.

---

## Parallel Example: User Story 2

```text
# After US1's window and host exist, the three US2 files are independent:
Task: T016 "Extend tests/GraphicsSettingsTests.cpp with persistence tests"
Task: T017 "Store on every change in app/GraphicsSettings.cpp"
Task: T018 "Load at startup in app/GameWindow.cpp"
# -> different files, no inter-dependency; one build+ctest after all three.
```

---

## Implementation Strategy

### MVP First (User Story 1 Only)

1. Phase 1 Setup: engine pointer bump (T001-T002).
2. Phase 2 Foundational: SSR retune, registry home, path helper, pure API, passthrough (T003-T008).
3. Phase 3 User Story 1: window, Game host, entry points, module registration (T009-T015).
4. **STOP and VALIDATE**: quickstart section D in the game; build + ctest + context_budget green.

### Incremental Delivery

1. Setup + Foundational -> foundation ready.
2. US1 -> live adjustment works (MVP - the spec's heart).
3. US2 -> preferences survive restarts.
4. US3 -> main menu entry.
5. US4 -> reset, clamps, corruption-proofing.
6. Polish -> docs, gates, reviewer, user's in-game validation.

### Single-Developer Note

This repo is effectively one developer (the agent roster executes steps): run the
phases in order; the [P] marks show where tasks may be batched into one working
session, not a requirement to split.

---

## Notes

- [P] = different files, no dependencies on incomplete tasks; [Story] labels map to spec.md stories.
- The spec's FR ids map to stories: FR-001..004 -> US1; FR-005..006 -> US2 (+ US4 edge); FR-007..009 -> US2/US4; FR-010 -> US4; FR-011 -> Foundational (clamps) + US4 (load clamp); FR-012 -> architecturally guaranteed (nothing reaches the sim) + T027 spot check; FR-013 -> US2 load + US3 menu.
- Constrained fields: every range/default in data-model.md entity 1 is cited by the implementing tasks (T007, T009, T010, T022) - citations, not restatements; task-specific narrowing noted where present (T003 hidden constants, T010 derived point resolution, T022 clamp location).
- Never drive or screenshot the game window; D-F are the user's checks.
- `external/NEE` code is never edited here - only the pointer moves (T002); engine changes go through user-merged PRs.
