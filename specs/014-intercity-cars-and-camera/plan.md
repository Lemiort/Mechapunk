# Implementation Plan: Intercity Cars, One Camera Row and Speed

**Branch**: `014-intercity-cars-and-camera` | **Date**: 2027-01-01 | **Spec**: [spec.md](./spec.md)

## Summary

Intercity cars become `TrainCar`s of a line number no metro line has, so clicks, outline, links and the camera treat both trains alike. The game keeps one lock for whatever is selected, and "Look at" only jumps. Both pages draw the same first rows from one helper. The view works out the selected one's speed from the same walk or track it is drawn on.

## Technical Context

**Language/Version**: C++23

**Primary Dependencies**: NEE (`external/NEE`, unchanged), Dear ImGui, glm

**Storage**: N/A, nothing saved

**Testing**: GoogleTest through ctest; `mechapunk-building-trial --parts m` in a hidden window

**Target Platform**: Windows, OpenGL 4.6

**Project Type**: desktop game

**Performance Goals**: the limits of `docs/requirements/quality.md`

**Constraints**: files under 10,000 tokens, modules under 25,000

**Scale/Scope**: one intercity train of four cars at a time

## Constitution Check

| Principle | Verdict |
| --- | --- |
| I Determinism | Pass: nothing in `sim/` changes |
| II Money | Pass: untouched |
| III Saves | Pass: no saved state |
| IV No teleporting | Pass: nothing is drawn elsewhere than before |
| V Small modules | Pass: checked by `scripts/context_budget.py` |
| Gates | REQ-344 in `civic-centre.md`, REQ-345 and REQ-346 in `ui-and-chronicle.md`; `docs/MODULES.md` and the architecture graph refreshed |

Checked again after the design: no violation.

## Project Structure

```text
app/Selection.hpp, PauseMenu.hpp, TrainPose.hpp, TrainPick.hpp   what is selected, the boxes clicks meet
app/IntercityTrain.*, IntercityWay.*, CityIntercity.cpp          the cars, their numbers, place and outline
app/CityView.*, CityRobots.cpp, CityTrains.cpp                   the speed of the selected one
app/Game*.cpp                                                    jump and lock
app/Speed.hpp, InspectorInternal.hpp, InspectorRobot.cpp, InspectorTrain.cpp, TrainLists.*   the pages
tests/SelectionTests.cpp, IntercityWayTests.cpp, TrainListsTests.cpp, TrainPickTests.cpp, PauseMenuTests.cpp
```
