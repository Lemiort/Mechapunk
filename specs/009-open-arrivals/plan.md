# Implementation Plan: Open Arrivals

**Branch**: `009-open-arrivals` (work on `master`) | **Date**: 2026-12-29 | **Spec**: [spec.md](./spec.md)

## Summary

The nightly number of newcomers goes. At midnight a growing town works out its free dorm beds, its free jobs less its jobless, and the free seats on the day's trains, and chooses as many newcomers as the least of them (REQ-318). Reasons and trials: [research.md](./research.md).

## Technical Context

**Language/Version**: C++23

**Primary Dependencies**: none new

**Storage**: JSON saves; version 95

**Testing**: GoogleTest through ctest; functional claims for seeds 1 to 20

**Target Platform**: Windows

**Project Type**: desktop game with a headless simulation library

**Performance Goals**: a full day's trains chosen in under 0.1 s (SC-004); the limits of `quality.md`

**Constraints**: deterministic; closed economy; modules within their budget

**Scale/Scope**: one rule in `sim/`, one setting removed

## Constitution Check

| Principle | Holds because |
|---|---|
| I. Determinism | Counts only; robots drawn from the saved stream in id order; no unordered iteration decides anything |
| II. Money | No new payment; savings come in as before when a train opens its doors |
| III. Saves | A setting goes: version 95, new fixture, README row |
| IV. No teleporting | Arrival by train is unchanged |
| V. Small modules | Rule lives in `Newcomers.cpp`; `LifeCycle.cpp` shrinks |
| Gates 1 to 4 | Registry entry REQ-318, budget check, review before it is ticked |

No violations.

## Project Structure

```text
sim/include/mechapunk/sim/Settings.hpp, sim/src/Settings.cpp   the setting goes
sim/include/mechapunk/sim/World.hpp                            ExpectImmigrants
sim/src/LifeCycle.cpp                                          midnight calls it
sim/src/Newcomers.cpp                                          the rule
sim/include/mechapunk/sim/Save.hpp, tests/fixtures/saves/      version 95
tests/ArrivalLimitsTests.cpp (new)                             the rule's tests
docs/requirements/construction.md, civic-centre.md             REQ-049, REQ-318
```

**Structure Decision**: No new module; the rule joins the newcomers module.
