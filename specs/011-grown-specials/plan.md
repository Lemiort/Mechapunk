# Implementation Plan: Special Buildings in Growing Towns

**Branch**: `011-grown-specials` (work on `master`) | **Date**: 2026-12-29 | **Spec**: [spec.md](./spec.md)

## Summary

The nightly review of construction asks two more questions: is the city short of malls, cinemas or theaters for its size, and which kind should the next workplace be. Such a site carries its style from the first night and gets its rooms on the last. It takes in the planned steps V1, V2, V4 and V5 (REQ-253, 254, 256, 257) and adds REQ-320. Reasons: [research.md](./research.md).

## Technical Context

**Language/Version**: C++23

**Primary Dependencies**: none new

**Storage**: JSON saves; version 96 ([data-model.md](./data-model.md))

**Testing**: GoogleTest through ctest; functional claims; 20 towns

**Target Platform**: Windows

**Project Type**: desktop game with a headless simulation library

**Performance Goals**: the limits of `quality.md`

**Constraints**: deterministic; closed economy; modules within their budget

**Scale/Scope**: rules in `sim/`, two lines on the site's page

## Constitution Check

| Principle | Holds because |
|---|---|
| I. Determinism | Counts over sorted lists; draws from the saved stream only |
| II. Money | Venues open through `OpenUnit`, whose capital moves between accounts |
| III. Saves | Version 96, new fixture, README row |
| IV. No teleporting | The site office closes at midnight, when no builder is in it, as before |
| V. Small modules | New `ConstructionVenues.cpp` and module `construction-venues` |
| Gates 1 to 4 | Registry entries, budget check, review before they are ticked |

No violations.

## Project Structure

```text
sim/src/ConstructionVenues.cpp (new)      what is short; the end of a special site
sim/src/Construction.cpp                  asks it, starts the sites
sim/src/ConstructionSites.cpp             a site with a given style
sim/src/ConstructionFloors.cpp            no rooms floor by floor for them
sim/src/ConstructionWorkplaceRedevelopment.cpp   leaves them standing
sim/src/CityBuildings.cpp, CityInternal.hpp      halls, shops and workspaces of a building
sim/src/Units.cpp, Venues.cpp             halls stay halls, mall units venues
sim/src/Settings.cpp, Save.cpp, their headers    data-model.md
app/InspectorProject.cpp, StatisticsConstruction.cpp   kind and reason
tests/ConstructionVenuesTests.cpp (new), tests/CityVenueStyleTests.cpp, tests/functional/
```
