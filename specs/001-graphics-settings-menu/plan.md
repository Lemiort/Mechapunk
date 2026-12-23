# Implementation Plan: Graphics Settings Menu

**Branch**: `001-graphics-settings-menu` (spec directory; game work commits to `master`) | **Date**: 2026-12-23 | **Spec**: [spec.md](./spec.md)

## Summary

Add a player-facing Graphics Settings menu to Mechapunk, riding on the updated NEE engine (`external/NEE` pointer bump to `bd50f8b`, already checked out, which brings the improved screen-space reflections and the `RenderSettings` API: `ApplyRenderSettings` / `LoadRenderSettings` / `SaveRenderSettings`). The menu exposes reflections (on/off, reach, step setting, step count), shadow quality, bloom and exposure/tone mapping; changes apply to the running city immediately through a new `GameRenderer::SetRenderSettings` passthrough, persist to `render-settings.json` under the user's data directory on every change, and are loaded at startup by both the game and the main menu. Graphics never touch `WorldState` or `SimSettings`: no save-version bump, no simulation influence (constitution Principles I and III).

## Technical Context

**Language/Version**: C++23 (LLVM-MinGW clang), per the project constitution.

**Primary Dependencies**: NEE engine (`external/NEE` submodule, conan editable `nee/0.1.0`) - new `RenderSettings.hpp` API, `ShadowSettings` on `DeferredPipeline`/`ForwardPipeline`, improved `DSScreenSpaceReflections.fsh`; Dear ImGui + the game's `UiTheme` (`theme::BeginPanel`/`EndPanel`); GLFW; glaze (JSON, inside NEE's load/save); spdlog (logging).

**Storage**: A player settings file `render-settings.json` under `UserDataDirectory()` (`%LOCALAPPDATA%\Mechapunk`), written by NEE's `SaveRenderSettings`, read by `LoadRenderSettings` with the game's defaults as fallback. The city save (`WorldState`) is explicitly untouched.

**Testing**: GoogleTest via CTest. New `tests/GraphicsSettingsTests.cpp` in the `layout_tests` target (pure parts + persistence round-trip, no window); a new case in `tests/UserDataTests.cpp` for the settings path. Existing gates: `cmake --build build/build/Release`, `ctest --test-dir build/build/Release -j 8 -LE functional`, `python scripts/context_budget.py`.

**Target Platform**: Windows (LLVM-MinGW), OpenGL 4.6 core via GLFW; desktop game.

**Project Type**: Desktop game (single C++ project; `app/` game + UI, `sim/` simulation library, `external/NEE` engine submodule, `tools/` helpers).

**Performance Goals**: A settings change visible in the rendered city within one second (SC-002); NEE's `ApplyRenderSettings` takes effect from the next frame. No new per-frame cost beyond the exposed settings themselves.

**Constraints**: No file over 10k tokens, no module over 25k tokens (Gate 2); every requirement carries a REQ tag (Gate 3); new files must join a module in `scripts/context_budget.py` (Principle V); the game window is never driven or screenshotted by agents (verification is build + ctest + user in the game); NEE code changes only via user-merged PRs (this feature only moves the submodule pointer).

**Scale/Scope**: ~5 exposed setting groups, 2 entry points (Main Menu, City panel + F2 key), 1 settings file, 3 new REQ entries (REQ-264..266).

## Constitution Check

*GATE: Must pass before Phase 0 research. Re-checked after Phase 1 design.*

| Principle / Gate | Status | How |
|------------------|--------|-----|
| I. Determinism Above All | PASS | Render settings live entirely in the `app/` view layer; nothing enters `WorldState`, `SimSettings` or any simulation path. The same seed plays out identically whatever the settings are (FR-012). The shipped SSR constants stay in `app/GameRenderer.cpp` as today - they are view tunables, not simulation numbers. |
| II. Money Adds Up | N/A | The feature touches no economy code. |
| III. Saves of the Current Version Load | PASS | No `WorldState` or save-format change: no `kCurrentSaveVersion`/`kGameVersion` bump, no fixture replacement. Settings are player files under the user data directory, independent of any city (FR-006). |
| IV. Robots Never Teleport | N/A | No simulation or view path changes. |
| V. Small Modules, Small Context | PASS | New feature gets its own files (`GraphicsSettings.hpp/.cpp`, `GraphicsSettingsTests.cpp`) and its own module in `scripts/context_budget.py`, per the `Gangs.hpp` pattern; pure parts stay header-inline in the `MainMenu.hpp` style. |
| Gate 1: Architecture & Docs Sync | PASS (planned) | New module registered in `context_budget.py`; `docs/MODULES.md` regenerated; `graphify-out/` refreshed for the changed files; `docs/REQUIREMENTS.md`, feature file, `docs/DECISIONS.md`, `docs/TRACE_REPORT.md` and `docs/PLAYER_README.md` updated in the same changes. |
| Gate 2: File Token Budget | PASS (planned) | New files are small (a window body + pure header); `python scripts/context_budget.py` run on every change. |
| Gate 3: End-to-End Traceability | PASS (planned) | New REQ-264..266 entries with work instructions; implementing code and tests carry `// REQ-XXX` tags; `TRACE_REPORT.md` regenerated in the same commit. |
| Gate 4: Verification Gate | PASS (planned) | Build + fitting ctest + `context_budget.py` + read-only `reviewer` agent review before any registry step is ticked. Check tier for view/UI work: build and ctest only (guide section 2). |

No violations; Complexity Tracking stays empty.

## Project Structure

### Documentation (this feature)

```text
specs/001-graphics-settings-menu/
├── plan.md              # This file (/speckit.plan command output)
├── research.md          # Phase 0 output (/speckit.plan command)
├── data-model.md        # Phase 1 output (/speckit.plan command)
├── quickstart.md        # Phase 1 output (/speckit.plan command)
├── contracts/           # Phase 1 output (/speckit.plan command)
│   ├── render-settings-file.md
│   └── graphics-settings-menu.md
└── tasks.md             # Phase 2 output (/speckit.tasks command - NOT created by /speckit.plan)
```

### Source Code (repository root)

```text
external/NEE/                        # submodule pointer bump 7967ec5 -> bd50f8b (no code change)

app/
├── UserData.hpp                     # CHANGE: DefaultRenderSettingsPath() beside DefaultSavePath/LogFilePath
├── GraphicsSettings.hpp             # NEW: pure parts (defaults, ranges, clamps, load/store helpers) + class declaration
├── GraphicsSettings.cpp             # NEW: the ImGui window (sections, reset, trade-off text)
├── GameRenderer.hpp                 # CHANGE: SetRenderSettings passthrough declaration
├── GameRenderer.cpp                 # CHANGE: SetRenderSettings (ApplyRenderSettings); boot SSR values -> tested defaults + comment
├── Game.hpp                         # CHANGE: GraphicsSettings member + open flag
├── GameWindow.cpp                   # CHANGE: constructor loads stored settings and applies them; F2 toggles the menu
├── GamePanels.cpp                   # CHANGE: "Graphics..." button in the City panel; tone mapping/bloom controls move
│                                    #   out of the Display header (statistics stay); Controls bullet list gains F2
├── MainMenu.hpp                     # CHANGE: graphics settings member
├── MainMenu.cpp                     # CHANGE: "Graphics" button + the window (edit and store only - no renderer here)

tests/
├── GraphicsSettingsTests.cpp        # NEW: defaults, clamps, reset, save/load round-trip, unknown keys, missing file
├── UserDataTests.cpp                # CHANGE: case for DefaultRenderSettingsPath()
└── CMakeLists.txt                   # CHANGE: GraphicsSettingsTests.cpp into layout_tests

CMakeLists.txt                       # CHANGE: app/GraphicsSettings.cpp into the mechapunk executable

scripts/context_budget.py            # CHANGE: new "graphics-settings" module
docs/
├── MODULES.md                       # REGENERATE (python scripts/context_budget.py --markdown)
├── REQUIREMENTS.md                  # CHANGE: header range, Features row, three open rows (REQ-264..266)
├── requirements/graphics-settings.md  # NEW: feature file with REQ-264..266 entries
├── requirements/rendering-and-weather.md  # CHANGE: REQ-202 text revised to the new SSR defaults
├── DECISIONS.md                     # CHANGE: decision entry for the settings menu
├── TRACE_REPORT.md                  # REGENERATE (python scripts/trace_report.py)
└── PLAYER_README.md                 # CHANGE: Display-section mention -> Graphics Settings menu
```

**Structure Decision**: Single-project desktop game, as captured above. The new feature follows the project's established patterns: pure testable parts header-inline (`MainMenu.hpp` style, testable from `layout_tests` via `mechapunk_layout` + `nee::nee`), the window body in a `.cpp` compiled only into the `mechapunk` executable, user files under `UserDataDirectory()` (task AJ), and one module per topic in `scripts/context_budget.py`.

## Complexity Tracking

> No Constitution Check violations - this section is intentionally empty.
