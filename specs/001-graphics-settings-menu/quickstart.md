# Quickstart: validating the Graphics Settings Menu

**Date**: 2026-12-23 | **Feature**: [spec.md](./spec.md) | **Model**: [data-model.md](./data-model.md)
**Contracts**: [render-settings-file.md](./contracts/render-settings-file.md), [graphics-settings-menu.md](./contracts/graphics-settings-menu.md)

Runnable validation scenarios proving the feature end-to-end. Sections A-C are
machine checks any agent runs; sections D-F are in-game checks the user runs
(agents never drive or screenshot the window - constitution, Build/Test).

## Prerequisites

- Repo root `D:\Projects\Mechapunk`, branch `master`, submodule checked out at
  the updated NEE (`git submodule status external/NEE` - the pointer commit
  records it; no `+` prefix).
- Build tree configured: `build/build/Release` (root CMake builds
  `external/NEE/build/Release` first via the `nee_engine` target).
- All commands from the repo root, Windows PowerShell.

## A. Build and unit checks (every commit)

```powershell
cmake --build build/build/Release
ctest --test-dir build/build/Release -j 8 -LE functional
python scripts/context_budget.py
```

Expected: build green; all quick tests pass (baseline 541/541 before this
feature, plus the new `GraphicsSettingsTests` cases and the new
`UserDataTests` case); `context_budget.py` exits 0 with no PROBLEM lines -
the new `graphics-settings` module and every touched file under budget.

New tests prove, without a window: shipped defaults (data-model entity 1),
range clamps, reset-to-defaults, save/load round-trip, unknown keys ignored,
missing file -> defaults (contracts/render-settings-file.md read rules).

## B. Registry and traceability checks

```powershell
rg -n "REQ-264|REQ-265|REQ-266" docs/requirements app tests
python scripts/trace_report.py   # regenerates docs/TRACE_REPORT.md
git diff --exit-code docs/TRACE_REPORT.md
```

Expected: each new REQ id appears in its feature file and as `// REQ-XXX`
tags in code and tests (Gate 3); the regenerated trace report matches the
committed one (ctest's TraceReport check enforces this in section A too).

## C. Determinism spot check (optional insurance for FR-012)

```powershell
build/build/Release/mechapunk-sim.exe --seed 1 --robots 2000 --days 6 --quiet
```

Expected: completes and reports exactly as before the feature - no sim code
changed, so output must be byte-identical. (The guide's tier for view/UI work
is build + ctest only; this is cheap confirmation, not a gate.)

## D. In game - live adjustment (US1, FR-004, SC-002)

1. Launch `build/build/Release/mechapunk.exe` bare (main menu appears).
2. Start a city; press **F2** (or click **Graphics...** in the City panel).
3. Change one setting in each section: reflections reach up, a shadow
   resolution down, bloom strength, tone mapping operator.
4. Expected: each change shows in the running city within a second; no reload,
   no restart; pausing/stepping still works with the menu open; values stay
   where set.

## E. In game - persistence and entry points (US2, US3, US4)

1. With changed settings, quit normally. Verify
   `%LOCALAPPDATA%\Mechapunk\render-settings.json` exists and holds the
   changed values (contract: file shape).
2. Relaunch; continue the city. Expected: every changed setting in effect
   from the first frame (SC-003).
3. At the main menu open **Graphics**, change a setting, then Continue.
   Expected: the change is in effect from the first rendered frame (FR-013);
   change one, Quit from the menu, relaunch - still stored (US3 scenario 3).
4. Press **Reset to defaults** in the menu; quit and relaunch. Expected:
   defaults in effect and persisted (FR-010, SC-006).
5. Delete `render-settings.json`; launch. Expected: defaults, no error
   (FR-007, SC-005). Corrupt it (write garbage); launch. Expected: defaults,
   playable, and `mechapunk.log` in the same directory carries the engine's
   "Cannot read render settings" warning - exactly one (FR-008).
6. Save the city (F5) with non-default settings; the save file contains no
   graphics data and the save version is unchanged (FR-006, SC-004).

## F. In game - the SSR look the update brings (REQ-202 revision)

1. In a city with wet streets (rain aid if needed), compare the old boot
   reach against the new default: towers and buildings within ~1 km mirror in
   the streets; no false reflections around them (the user's mirror-street
   findings at stepScale 12).
2. At a 1440p/4K window, raise the step size or step count in the menu and
   watch coverage return (clarification Q2 - no auto-adaptation).
3. Note accepted trade-offs: thin objects (lampposts, wires, railings) can be
   missed at long range; frame rate at 128 steps / 1 km reach is the user's
   call.

## Done when

A-C pass on every commit; D-F pass once per feature in the user's session.
A step in `docs/requirements/graphics-settings.md` is ticked only when all
four Verification Gate conditions hold (constitution Gate 4), including the
read-only reviewer agent's check.
