# Implementation Plan: Crowds in Their Place

**Branch**: `021-crowds-in-place` | **Date**: 2027-01-02 | **Spec**: [spec.md](spec.md) | **Research**: [research.md](research.md)

## Summary

Four changes to how robots are drawn, none to the simulation. Workers stand at beds instead of lying in them. Robots waiting for a lift get places the view keeps. Walking robots cost less in each picture, and the speed check times a rush hour. Robots near the camera step aside for each other.

## Technical Context

**Language/Version**: C++23

**Storage**: none; the save version stays 104

**Testing**: GoogleTest (`tests/FloorRoomsTests.cpp`, `tests/PlaceRulesTests.cpp`, new `tests/LiftQueueTests.cpp`, `tests/StepWaysTests.cpp`, `tests/StepAsideTests.cpp`), `tests/quality_scripts_test.py`, and `mechapunk-building-trial` for pictures and times

**Performance Goals**: at most 33.3 ms a picture with 23,000 robots at 06:30; today's limits of REQ-299 unbroken

**Constraints**: every file under 10,000 tokens, every module under 25,000. NEE is not changed; if the measurement points there, that goes into a pull request the user merges

## Constitution Check

- Determinism: the simulation is not touched; a city saves byte for byte the same (SC-006). Pass.
- Money, saves: not touched. Pass.
- No teleporting: a place at a lift is kept and walked to, a robot left out is placed exactly when it is seen again, and stepping aside is a smooth function of who is near. Each has a test. Pass.
- Small modules: `app/CityView.hpp` is full, and `floor-rooms`, `route-walks` and `view-core` nearly so. New code goes into new files and modules; the view gets one member for them, paid for by moving existing ones out. Pass, to be watched.
- Requirements: REQ-361 to REQ-364, one a story, registered by T001 before any code.

## Requirements and files

| Story | REQ | New files | Changed files |
|---|---|---|---|
| 1 | REQ-361 | none | app/FloorRooms.cpp |
| 2 | REQ-362 | app/LiftQueue.hpp, app/LiftQueue.cpp | app/CityRoutes.cpp, app/RouteWalks.hpp |
| 3 | REQ-363 | app/StepWays.hpp, app/StepWays.cpp, tools/building_trial/Rush.cpp | app/CityRoutes.cpp, app/CityView.cpp, scripts/speed_check.py, scripts/quality_limits.json |
| 4 | REQ-364 | app/StepAside.hpp, app/StepAside.cpp | app/CityView.cpp |

## Decisions

The reasons and what was rejected are in [research.md](research.md).

- **Beds in a workspace are stood at**, by the rule of a workbench (R1).
- **The view keeps the queue at a lift**, not the simulation (R2).
- **Measure before changing anything for speed**, and stop as soon as the limit holds with room to spare (R3).
- **Stepping aside has no memory** and never changes when a robot arrives (R4).
- **Story 4 comes last** and has its own timing. If it breaks a limit, it reaches less far from the camera or is left out.

## Order

Stories 1 and 2 are independent and small. Story 3 follows, then Story 4, which needs its savings and its rush-hour check. Each story is reviewed, committed and pushed on its own.
