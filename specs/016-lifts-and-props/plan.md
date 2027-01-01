# Implementation Plan: Lifts That Are Seen and Modelled Props

**Branch**: `016-lifts-and-props` | **Date**: 2027-01-01 | **Spec**: [spec.md](spec.md)

## Summary

One function says where a building's lift shafts are (`LiftShafts`), and the walls, the ways and the cars all use it. A rider's place comes from the car's own timetable (`LiftRide`). The props are made by a Blender script in `art/props` and drawn as kit ornaments with up to four parts.

## Technical Context

**Language/Version**: C++23; Python for Blender 5.3

**Primary Dependencies**: NEE, glm; Blender, run without a window, to make the models

**Storage**: none; the save version stays 103

**Testing**: GoogleTest (`tests/LiftTests.cpp`, `PlanWaysTests`, `RouteRidesTests`, `ObjectDrawsTests`, `CartonShelvesTests`), pictures of `mechapunk-building-trial`

**Constraints**: 60 fps in the eight views; every file under 10,000 tokens, every module under 25,000

## Constitution Check

- Determinism, money, saves: the simulation is not touched. Pass.
- No teleporting: the rider's height is continuous and the car's. Pass.
- Requirements registered: REQ-349, REQ-350. Pass.
- Small modules: new module `lifts`. Pass.

## Project Structure

```text
app/LiftShafts.hpp, .cpp    where the shafts are
app/LiftRide.hpp            a rider's place and the doors, minute by minute
app/CityLifts.cpp           cars, doors and single ornaments drawn
app/RouteWalks.hpp          out of the car at the start of the next step
art/props/make_props.py     the models
assets/models/deco/         <name>.obj, _soft, _dark, _accent
```
