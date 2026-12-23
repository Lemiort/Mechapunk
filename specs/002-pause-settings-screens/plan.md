# Implementation Plan: Pause Menu and Full-Screen Settings

**Branch**: `002-pause-settings-screens` (work is committed to `master`, constitution) | **Date**: 2026-12-23 | **Spec**: [spec.md](./spec.md)

## Summary

Replace feature 001's floating, store-on-change window with one settings screen (Save / Cancel / Reset) used by the main menu and by a new in-game pause menu, and let the player leave a city back to the main menu. View layer only: `sim/` is not touched.

Delivered in three steps, each its own REQ and commit, each building and playable:

| REQ | Step | Spec requirements |
| --- | --- | --- |
| REQ-267 | Settings draft with Save/Cancel; main menu settings screen. The in-game window stays for now and gets the same buttons. | FR-001..007 |
| REQ-268 | Pause menu, in-game settings with live preview, Exit to desktop; old window, button and F2 removed. | FR-008..015, FR-019 (FR-008 and FR-014 for Exit to desktop only) |
| REQ-269 | Exit to main menu and the menu/game session loop. | FR-016..018; completes FR-008 and FR-014 |

## Technical Context

**Language/Version**: C++23, LLVM-MinGW clang

**Primary Dependencies**: NEE (`external/NEE`, unchanged), Dear ImGui, GLFW

**Storage**: `render-settings.json` (unchanged shape); city save (unchanged version)

**Testing**: GoogleTest (`layout_tests`), ctest; in-game checks by the user

**Target Platform**: Windows 11, OpenGL 4.6

**Project Type**: desktop game

**Performance Goals**: preview within one second; no added per-frame cost while the menu is closed

**Constraints**: module budget (25k tokens), file budget (10k); `ui` is at 21.4k

**Scale/Scope**: 3 screens (main menu, pause, settings); about 10 files

## Constitution Check

| Principle / gate | Status |
| --- | --- |
| I. Determinism | Pass: nothing reaches `WorldState` or `SimSettings`. Pausing is the existing host pause. |
| II. Money adds up | Pass: not touched. |
| III. Saves load | Pass: no format change, no version bump. |
| IV. No teleporting | Pass: not touched. |
| V. Small modules | Pass with a new `pause-menu` module; the in-game pause code goes there, not into `ui`. |
| Gate 1 docs/graph | `docs/MODULES.md`, `graphify-out/` refreshed with each step. |
| Gate 3 traceability | REQ-267..269; REQ-264..266 text corrected in the step that replaces each behaviour. |
| Gate 4 verification | Build, ctest, context budget, reviewer before each tick. |
| Build/Test tier | View/UI: build and ctest only. No window driving. |

Re-checked after design: unchanged.

## Project Structure

### Documentation

```text
specs/002-pause-settings-screens/
├── spec.md, plan.md, research.md, data-model.md, quickstart.md
├── contracts/ui-screens.md
└── tasks.md            # /speckit-tasks
```

### Source

```text
app/
├── GraphicsSettings.hpp/.cpp   # committed + draft; screen body (267)
├── MainMenu.hpp/.cpp           # settings screen (267); reusable across runs (269)
├── PauseMenu.hpp/.cpp          # NEW: pure state machine + pause drawing (268)
├── GamePause.cpp               # NEW: Game's pause, preview and exit bodies (268)
├── Game.hpp, GameWindow.cpp    # Esc routing, input blocking, Run() outcome
├── GameSelection.cpp           # no change expected
├── GamePanels.cpp              # panels hidden; button, F2 line removed
├── Updater.hpp/.cpp            # download can be cancelled on exit (269)
└── main.cpp                    # owns settings; session loop (269)
tests/
├── GraphicsSettingsTests.cpp   # draft/save/cancel/reset
├── PauseMenuTests.cpp          # NEW
└── MenuTests.cpp               # session options
CMakeLists.txt, tests/CMakeLists.txt, scripts/context_budget.py,
scripts/trace_report.py, README.md, ROADMAP.md,
docs/{REQUIREMENTS.md, requirements/graphics-settings.md, IMPLEMENTATION_GUIDE.md, DECISIONS.md,
PLAYER_README.md, MODULES.md, TRACE_REPORT.md}
```

**Structure Decision**: keep the `app/` layout; one new module `pause-menu` (`PauseMenu.hpp`, `PauseMenu.cpp`, `GamePause.cpp`, `PauseMenuTests.cpp`). `PauseMenu.hpp` is header-inline and ImGui-free so tests link it, as `GraphicsSettings.hpp` is.

## Complexity Tracking

No violations.
