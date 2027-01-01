# Implementation Plan: Metro Cars You Can Select

**Branch**: `013-metro-train-cars` | **Date**: 2027-01-01 | **Spec**: [spec.md](./spec.md)

## Summary

A click meets an oriented box round each drawn car. The selection names a line, a train and a car that keeps its number when the train turns. The car's meshes go through the selected robot's outline pass once more. A page in the inspector reads the timetable and the riders' booked routes through plain, tested functions.

## Technical Context

**Language/Version**: C++23

**Primary Dependencies**: NEE (`external/NEE`, unchanged), Dear ImGui, glm

**Storage**: N/A, nothing saved

**Testing**: GoogleTest through ctest; pictures of `mechapunk-building-trial` in a hidden window

**Target Platform**: Windows, OpenGL 4.6

**Project Type**: desktop game

**Performance Goals**: the limits of `docs/requirements/quality.md`

**Constraints**: files under 10,000 tokens, modules under 25,000

**Scale/Scope**: a few dozen trains of two cars

## Constitution Check

| Principle | Verdict |
| --- | --- |
| I Determinism | Pass: nothing in `sim/` changes |
| II Money | Pass: untouched |
| III Saves | Pass: no saved state, no version bump |
| IV No teleporting | Pass: trains and riders are drawn as before |
| V Small modules | Pass: new files `app/TrainPick.hpp`, `app/TrainLists.*`, `app/InspectorTrain.cpp`, each in a module |
| Gate 1 Docs | `docs/MODULES.md` and the architecture graph are refreshed |
| Gate 2 Budget | `scripts/context_budget.py` runs in ctest |
| Gate 3 Traceability | REQ-342 (click and outline) and REQ-343 (page and links) in `docs/requirements/metro.md` |

Checked again after the design: no violation, so no complexity to justify.

## Project Structure

### Documentation (this feature)

```text
specs/013-metro-train-cars/
├── spec.md
├── plan.md
├── research.md
├── data-model.md
├── quickstart.md
├── tasks.md
└── checklists/requirements.md
```

There are no contracts: the game offers no interface to other programs here.

### Source Code (repository root)

```text
app/Selection.hpp, PickChoice.hpp, PauseMenu.hpp     what is selected and what a click means
app/TrainPick.hpp                                    a car's box, and the car that keeps its number
app/CityPicking.cpp, CityTrains.cpp, CityView.hpp    the drawn cars, met by the click's ray
app/TrainModels.*, SelectionOutline.*, GameRenderer.* the outline
app/TrainLists.*                                     the page's facts, without a window
app/InspectorTrain.cpp, InspectorLine.cpp, InspectorRobot.cpp, Inspector.cpp, Links.*
tests/TrainPickTests.cpp, TrainListsTests.cpp, PickChoiceTests.cpp, SelectionTests.cpp, PauseMenuTests.cpp
```

**Structure Decision**: the logic stands in plain headers and files a test reads without a window; the view and the pages only call it.
