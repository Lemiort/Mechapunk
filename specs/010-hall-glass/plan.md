# Implementation Plan: Hall Glass

**Branch**: `010-hall-glass` (work on `master`) | **Date**: 2026-12-29 | **Spec**: [spec.md](./spec.md)

## Summary

Panes before a tall hall carry the hall's box and picture, and the window shader traces that box instead of a room a storey high (REQ-319). Reasons: [research.md](./research.md).

## Technical Context

**Language/Version**: C++23, GLSL 4.60; Python for the picture

**Primary Dependencies**: none new

**Storage**: none; saves unchanged

**Testing**: GoogleTest through ctest; pictures of the object viewer

**Target Platform**: Windows

**Project Type**: desktop game

**Performance Goals**: the limits of `quality.md`

**Constraints**: modules within their budget; view only

**Scale/Scope**: four kinds of hall

## Constitution Check

| Principle | Holds because |
|---|---|
| I. Determinism | View only; the simulation does not change |
| II. Money | Not touched |
| III. Saves | Not touched |
| IV. No teleporting | Doors and ways stay where they are |
| V. Small modules | A new small file for the halls; budgets checked |
| Gates 1 to 4 | Registry entry REQ-319, budget check, review before it is ticked |

No violations.

## Project Structure

```text
app/HallGlass.hpp, app/KitHalls.cpp (new)            which walls stand before a hall, their panes
app/BuildingKit*.hpp, app/KitLook.*                  a pane carries its hall
app/InteriorWindowLook.*, assets/shaders/InteriorWindow.fsh   the hall's box and picture
app/FacadeKinds.cpp, app/SimpleBuilding.cpp          far buildings
app/BootAssets.*, app/GameRenderer.cpp               loading
scripts/make_hall_atlas.py, assets/textures/halls.png         the pictures
tests/HallGlassTests.cpp (new)
```

**Structure Decision**: A module of its own, `hall-glass`.
