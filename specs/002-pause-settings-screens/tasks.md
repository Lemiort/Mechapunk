# Tasks: Pause Menu and Full-Screen Settings

**Input**: [plan.md](./plan.md), [spec.md](./spec.md), [research.md](./research.md), [data-model.md](./data-model.md), [contracts/ui-screens.md](./contracts/ui-screens.md), [quickstart.md](./quickstart.md)

**Tests**: included (plan lists them). Write each story's tests first and see them fail.

**Rules for every commit**: build, `ctest --test-dir build/build/Release -j 8 -LE functional`, `python scripts/context_budget.py`; regenerate `docs/TRACE_REPORT.md` when a REQ tag or registry file changes; commit to `master` and push; `sim/` stays untouched; never drive or screenshot the game window.

## Phase 1: Setup (registry, one commit)

- [X] T001 Add open entries REQ-267 (H1 settings screen), REQ-268 (H2 pause menu and exit to desktop), REQ-269 (H3 exit to main menu) to `docs/requirements/graphics-settings.md` in the registry's step format (Status, Module(s), Save change: no, Depends on, Do, Tests, Check, Open files), taking scope from the table in plan.md; update the REQ coverage line
- [X] T002 [P] Add the three rows to the open table of `docs/REQUIREMENTS.md`; update the intro's ranges and counts and the feature table's coverage
- [X] T003 [P] Add the three steps to "Recommended next" in `ROADMAP.md`, to `RECOMMENDED_ORDER` in `scripts/trace_report.py` and to the task list in section 8 of `docs/IMPLEMENTATION_GUIDE.md`; extend the open-step REQ range in the guide's section 10 and in the head of `ROADMAP.md`
- [X] T004 [P] Add a "superseded in part by 002" note to `specs/001-graphics-settings-menu/spec.md` naming the requirements listed in this spec's "Relation to feature 001"
- [X] T005 Regenerate `docs/TRACE_REPORT.md`, run ctest, commit these changes with `specs/002-pause-settings-screens/`, `CLAUDE.md` and `.specify/extensions/agent-context/agent-context-config.yml`, and push

## Phase 2: Foundational

None. Each story builds on the one before it.

## Phase 3: US1 - Settings screen with Save and Cancel (P1, REQ-267) MVP

**Goal**: one settings screen with Save, Cancel and Reset, used by the main menu.

**Independent test**: quickstart.md step 1.

- [X] T006 [US1] In `tests/GraphicsSettingsTests.cpp` add tests for open, edit, reset, save and cancel over data-model.md `Graphics settings.committed` and `Graphics settings.draft`, including: reset then cancel keeps the old values, save clamps, a failed write keeps committed. Reuse `ScopedUserDataBase` with a unique name per test
- [X] T007 [US1] In `app/GraphicsSettings.hpp` hold data-model.md `Graphics settings.committed` and data-model.md `Graphics settings.draft`, with Open, Save (clamp with `ClampRenderSettings`, then store), Cancel and Reset; tag `// REQ-267`
- [X] T008 [US1] In `app/GraphicsSettings.cpp` turn `Draw` into the screen body of contracts/ui-screens.md "Settings screen": edits the draft, footer Save / Cancel / Reset to defaults, reports whether the draft changed and which button was pressed; `ImGuiSliderFlags_AlwaysClamp` on every slider (research.md R3); remove store-on-change
- [X] T009 [US1] In `app/GameWindow.cpp` adapt the existing in-game window to the new body: Open when shown, apply the draft on change, apply committed on Cancel; Save and Cancel close it; the title-bar close and a second F2 count as Cancel
- [X] T010 [US1] Load one `GraphicsSettings` in `app/main.cpp` and pass it by reference to `MainMenu` and `Game` (`app/MainMenu.hpp`, `app/Game.hpp`, `app/GameWindow.cpp`), research.md R1
- [X] T011 [US1] In `app/MainMenu.cpp` rename the button to "Settings" and draw the screen over the splash in place of the title, buttons and update controls; Esc is Cancel
- [X] T012 [US1] Correct the store-on-change text of REQ-264..266 in `docs/requirements/graphics-settings.md` (name REQ-267); update `docs/DECISIONS.md` and `docs/PLAYER_README.md`; refresh `docs/MODULES.md` and `graphify-out/`
- [X] T013 [US1] Run the checks and the `reviewer` agent; move REQ-267 to Implemented rules with its pending user check, update `docs/REQUIREMENTS.md`, `docs/IMPLEMENTATION_GUIDE.md`, `ROADMAP.md`, `scripts/trace_report.py` and the trace report; commit and push

## Phase 4: US2 - Pause menu with live settings (P1, REQ-268)

**Goal**: Esc pauses and opens a menu; settings preview on the city; the old window is gone.

**Independent test**: quickstart.md steps 2 and 3. Committed together with Phase 5 (one REQ).

- [X] T014 [US2] Create `tests/PauseMenuTests.cpp` for every non-exit row of data-model.md "Pause state" (`Pause state.screen`, `Pause state.wasPaused`), and for `AnythingSelected` with each selection field set alone; add the file to `layout_tests` in `tests/CMakeLists.txt`
- [X] T015 [US2] Create `app/PauseMenu.hpp`: header-inline, ImGui-free state machine over data-model.md `Pause state.screen` and data-model.md `Pause state.wasPaused`, and a pure `AnythingSelected` check over the selection's fields (spec FR-009); tag `// REQ-268`
- [X] T016 [US2] Create `app/PauseMenu.cpp` drawing the buttons of contracts/ui-screens.md "Pause menu" (no background, centred, no ini); add it to `CMakeLists.txt`; add module `pause-menu` to `scripts/context_budget.py`, naming `app/PauseMenu.hpp`, `app/PauseMenu.cpp` and `tests/PauseMenuTests.cpp` (T017 adds `app/GamePause.cpp`)
- [X] T017 [US2] Create `app/GamePause.cpp` (declarations in `app/Game.hpp`, listed in `CMakeLists.txt` and the `pause-menu` module): open and close with pause restore, the left-column settings screen at alpha 0.6, preview on change, committed re-applied on Cancel
- [X] T018 [US2] In `app/GameWindow.cpp` handle Esc before the `WantsKeyboard` check while a menu is open; with none open, clear any selection first (spec FR-009, `AnythingSelected`) and open the menu only when nothing is selected. Block input per contracts/ui-screens.md "Keys while a menu is open" (keys, held input, mouse, wheel; research.md R6); remove F2 and the floating-window host
- [X] T019 [US2] In `app/GamePanels.cpp` draw only the menu while it is open (no City panel, statistics, inspector or double-click handling), remove the "Graphics..." button and F2 line, and set the Esc help line from contracts/ui-screens.md "Help text"

## Phase 5: US3 - Exit to desktop (P2, REQ-268)

**Goal**: leave from the pause menu without losing the city.

**Independent test**: quickstart.md steps 5 and 6.

- [X] T020 [US3] In `tests/PauseMenuTests.cpp` add the exit rows of data-model.md "Pause state", including `Pause state.error` on a failed save and its clearing
- [X] T021 [US3] Add the game outcome (data-model.md "Game outcome") to `app/Game.hpp`, `app/GameWindow.cpp` and `app/main.cpp`; in `app/GamePause.cpp` record an exit request, save after the frame while the simulation still runs, and leave on success without saving again, or on a failed save stay and set data-model.md `Pause state.error` (research.md R5); log which exit was chosen, replacing today's Esc log line; "Exit to desktop" in `app/PauseMenu.cpp`
- [X] T022 [US3] Correct REQ-265 in `docs/requirements/graphics-settings.md` (window, button and F2 replaced by REQ-268); update the Esc row in the root `README.md`; update `docs/DECISIONS.md`, `docs/PLAYER_README.md`, `docs/MODULES.md` and `graphify-out/`
- [X] T023 [US3] Run the checks and the `reviewer` agent; move REQ-268 to Implemented rules with its pending user check, update `docs/REQUIREMENTS.md`, `docs/IMPLEMENTATION_GUIDE.md`, `ROADMAP.md`, `scripts/trace_report.py` and the trace report; commit and push

## Phase 6: US4 - Return to the main menu (P2, REQ-269)

**Goal**: city to menu and back, any number of times in one run.

**Independent test**: quickstart.md step 4.

- [X] T024 [US4] In `tests/MenuTests.cpp` test the next-session options of research.md R9 (Continue after `--new` or New Game generates no city; `lookAt`, `cameraPose`, `follow` cleared; save path and city settings kept); in `tests/PauseMenuTests.cpp` test the main-menu exit
- [X] T025 [US4] Add the next-session options function to `app/Startup.hpp`, where `Options` is defined (research.md R9); tag `// REQ-269`
- [X] T026 [US4] In `app/MainMenu.hpp` and `app/MainMenu.cpp` make the menu reusable: overlay, splash, title font and save standing made inside `Run()` and released on return; decision state reset; update check and download state kept (research.md R8). In `app/Updater.hpp` and `app/Updater.cpp` let the workers' transfers stop on request, so destroying the menu never waits for the network, leaving no staged marker behind (research.md R8)
- [X] T027 [US4] Add "Exit to main menu" and its outcome to `app/PauseMenu.hpp`, `app/PauseMenu.cpp` and `app/GamePause.cpp`; make `~Game` in `app/GameWindow.cpp` clear its GLFW callbacks
- [X] T028 [US4] In `app/main.cpp` loop menu and game per data-model.md "Run loop": launches with arguments start at the game and make the menu only when first needed; destroy the menu before the window and before `SpawnUpdaterIfStaged`
- [X] T029 [US4] Update `docs/DECISIONS.md`, `docs/PLAYER_README.md`, `docs/MODULES.md` and `graphify-out/`
- [X] T030 [US4] Run the checks and the `reviewer` agent; move REQ-269 to Implemented rules with its pending user check, update `docs/REQUIREMENTS.md`, `docs/IMPLEMENTATION_GUIDE.md`, `ROADMAP.md`, `scripts/trace_report.py` and the trace report; commit and push

## Phase 7: Polish

- [X] T031 Run quickstart.md "Every step", confirm `git log -p 3b8c2d3..HEAD -- sim/` is empty, tick this file, push, and hand the user the in-game steps 1-6

## Dependencies and order

T001-T005, then US1, US2, US3, US4 in that order, then T031. US2 needs US1's screen; US3 needs the pause menu; US4 needs the exits.

## Parallel opportunities

Only T002-T004 (separate files). The stories share `Game`, `MainMenu` and `main.cpp`, so run them one after another. Each test task (T006, T014, T020, T024) comes before its implementation.

## Strategy

The MVP is US1: the new settings screen at the main menu, with the old in-game window still working. Stop after any of T013, T023 or T030 and the game builds and plays.
