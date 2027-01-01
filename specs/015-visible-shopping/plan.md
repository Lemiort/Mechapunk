# Implementation Plan: Visible Shopping and Opened Boxes

**Branch**: `015-visible-shopping` | **Date**: 2027-01-01 | **Spec**: [spec.md](./spec.md)

## Summary

The frame already says who holds shopping, so the cast places a prop at the fist of whoever does. Shop shelves become places for guests, taken first. The box not full is drawn from plain boxes. The host counts the opened building's goods for every frame.

## Technical Context

**Language/Version**: C++23

**Primary Dependencies**: NEE (`external/NEE`, unchanged), glm

**Storage**: N/A, nothing saved

**Testing**: GoogleTest through ctest; pictures in a hidden window

**Target Platform**: Windows, OpenGL 4.6

**Project Type**: desktop game

**Performance Goals**: the limits of `docs/requirements/quality.md`

**Constraints**: files under 10,000 tokens, modules under 25,000

**Scale/Scope**: about 300 bags at once in a city of 10,000 robots, those within 120 m drawn

## Constitution Check

| Principle | Verdict |
| --- | --- |
| I Determinism | Pass: nothing in `sim/` changes |
| II Money | Pass: untouched |
| III Saves | Pass: no saved state |
| IV No teleporting | Pass: robots walk to their new places as to the old |
| V Small modules | Pass: checked by `scripts/context_budget.py` |
| Gates | REQ-347 and REQ-348 in `goods-and-trade.md`; `docs/MODULES.md` and the architecture graph refreshed |

Checked again after the design: no violation.

## Project Structure

```text
app/RobotHand.*, RobotStore.*, RobotCast.*, Props.*, CityView.cpp   the bag at the fist
app/FloorRooms.cpp, Interior.hpp, RoomSpots.cpp                     places at the shelves
app/CartonShelves.*, ShelfGoods.cpp                                 the open box
app/SimulationHost.*, CityCartons.cpp, GamePanels.cpp               goods of this minute
tests/RobotHandTests.cpp, RoomSpotsTests.cpp, BusinessRoomsTests.cpp, ShelfGoodsTests.cpp, CartonShelvesTests.cpp, SimulationHostTests.cpp
```
