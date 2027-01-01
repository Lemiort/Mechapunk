# Implementation Plan: Storerooms That Belong to Somebody, Boxes to Select

**Branch**: `020-stores-and-boxes` | **Date**: 2027-01-01 | **Spec**: [spec.md](spec.md)

## Summary

The plan says whose a stock room is (`LabUnit::storeOf`), and walls, furniture, goods, clicks and lamps follow it. Each box laid out gets a number and a share of the stock, so a click can name it and its page can list its things.

## Technical Context

**Language/Version**: C++23

**Storage**: none; the save version stays 104

**Testing**: GoogleTest (`tests/StoredBoxesTests.cpp`, `tests/BusinessRoomsTests.cpp`, `tests/CityHallInteriorTests.cpp`, `tests/SimulationHostTests.cpp`, `tests/PickChoiceTests.cpp`) and `mechapunk-building-trial --parts g`, which clicks boxes in a real city

**Constraints**: NEE is not changed; every file under 10,000 tokens, every module under 25,000

## Constitution Check

- Determinism: only plans and the view change; the plan depends on the building alone. Pass.
- Saves: units keep their order, so rooms of older saves stay where they are. Pass.
- Requirements registered: REQ-356, REQ-357. Pass.

## Decisions

- **A stock room is part of its shop**, not a room of the simulation: it has no staff or owner of its own, and a new room would change saves.
- **The door is kept free in the simulation too** (`ShelfSpotsOf`), since shops stock by their shelves.
- **City Hall's other rear wing is a foyer**: nothing is kept there.
- **A box is a place, a kind and a number**, not an item: goods are counted, and the boxes are laid from the counts. The box keeps its number while the stock changes, so its contents may change as things are sold.
- **Shared stores** (racks, makers' halls) are named by their building.
- **Only the watched box's goods are published**, as for the watched room.
