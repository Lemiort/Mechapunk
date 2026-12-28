# Implementation Plan: Civic Centre

**Branch**: `008-civic-centre` (work is committed to `master`, constitution) | **Date**: 2026-12-28 | **Spec**: [spec.md](./spec.md)

## Summary

The middle block of every city becomes a square with City Hall north of it and a dead-end intercity station south of it. The three are buildings of a new kind, so routes, visits and saves work with them as they are. Newcomers wait in a list until their train opens its doors. Metro track gets heights by crossing, so two lines can pass below the square. Reasons and measurements are in [research.md](./research.md).

| REQ | Step | Story | Spec requirements | Save |
| --- | --- | --- | --- | --- |
| REQ-302 | CC1. The centre on the land | US1 | FR-001..004, FR-006, FR-014 | yes |
| REQ-303 | CC2. The square drawn | US1 | FR-005 | |
| REQ-304 | CC3. City Hall's building | US2 | FR-007, FR-009, FR-011, FR-033 | yes |
| REQ-305 | CC4. Clerks | US2 | FR-010; SC-005 | yes |
| REQ-306 | CC5. The clock, and City Hall's pages | US2 | FR-008, FR-011; SC-006 | |
| REQ-307 | CC6. Models of the station and the train | US3 | FR-012, FR-016, FR-035 | |
| REQ-308 | CC7. The station, its track and its trains | US3 | FR-012, FR-013, FR-015, FR-017 | yes |
| REQ-309 | CC8. Newcomers come by train | US3 | FR-018, FR-020..022; SC-003, SC-004 | yes |
| REQ-310 | CC9. The way from the train to the street | US3 | FR-019 | |
| REQ-311 | CC10. The square as a place to go | US4 | FR-023..025, FR-028; SC-007 | yes |
| REQ-312 | CC11. Performers and tips | US4 | FR-024, FR-026..028 | yes |
| REQ-313 | CC12. Life on the square drawn, and its page | US4 | FR-025, FR-029 | |
| REQ-314 | CC13. Metro track below ground | US5 | FR-030, FR-031; SC-008 | yes |
| REQ-315 | CC14. Ramps and the underground station drawn | US5 | FR-032 | |
| REQ-316 | CC15. Claims, limits, documents | all | FR-034, FR-035; SC-001..009 | |

The steps come in this order; two steps with a save change never run at once. CC6 can be done any time after the plan. CC8 and CC9 go out together: without CC9 a newcomer would jump. After CC5, CC9 and CC12 there is something whole to show the user.

## Technical Context

**Language/Version**: C++23, LLVM-MinGW clang; Python 3 for the model export

**Primary Dependencies**: none new; NEE unchanged (R15); sculta for models (R14)

**Storage**: the save format changes in eight steps; no migration, older saves stop loading

**Testing**: GoogleTest and ctest; staged worlds for rules; claims on seeds 1 to 20 for generated cities

**Target Platform**: Windows 11, OpenGL 4.6

**Project Type**: desktop game with a headless runner and a viewer program

**Performance Goals**: the limits in `scripts/quality_limits.json` hold unchanged

**Constraints**: file 10k tokens, module 25k. `generation`, `building-kit`, `money` and `validation` are full or nearly so (R16)

**Scale/Scope**: towns from 30 robots, cities to 30000; three buildings, one line, about six newcomers a day in a town

## Constitution Check

| Principle / gate | Status |
| --- | --- |
| I. Determinism | Pass: places follow from the grid without draws; tunable numbers are settings (data-model.md), the sizes of the centre are fixed geometry like the heights of track today; performers and tips draw from `state_.random` in id order. Every seed gives another city than before, which is intended. |
| II. Money adds up | Pass: savings through `ChangeMoney` at arrival, tips through `Pay`, wages as for any job. |
| III. Saves load | Pass: eight version bumps, each with its fixture. |
| IV. No teleporting; validation | Pass, and better than today: newcomers no longer appear at home. New state is validated in the step that adds it. |
| V. Small modules | Pass with work: two pure moves come first (CC1). |
| Gate 1 docs and graph | The graph report was built at `7a04ecb`; refresh it before CC1. `MODULES.md`, the guide, `DECISIONS.md` (its open question on civic halls is answered) and `ROADMAP.md` follow in the steps. |
| Gate 2 token budget | `python scripts/context_budget.py` at every step. |
| Gate 3 traceability | REQ-302 to REQ-316, in a new `docs/requirements/civic-centre.md`, written with the tasks before CC1. |
| Gate 4 verification | Build, ctest, budget and the `reviewer` agent before each tick. |

Re-checked after design: unchanged, no violations to justify.

## Project Structure

### Documentation

```text
specs/008-civic-centre/
├── spec.md, plan.md, research.md, data-model.md, quickstart.md
├── checklists/requirements.md
├── contracts/centre-geometry.md   # numbers the simulation and the view share
├── contracts/newcomers.md         # held homes and jobs, the way off the train
└── tasks.md                       # /speckit-tasks
```

### Source

```text
sim/include/mechapunk/sim/
├── Centre.hpp                     # NEW: CityCentre, its geometry, DeckAt (CC1, CC13)
├── Intercity.hpp                  # NEW: line, timetable, Newcomer (CC7, CC8)
└── Performance.hpp                # NEW (CC11)
sim/src/
├── CityCentre.cpp                 # NEW: gaps, strip, civic lots (CC1, CC3, CC7)
├── CityGrid.cpp                   # NEW: streets and stations, moved out of City.cpp (CC1)
├── ValidationCentre.cpp           # NEW (CC1 on)
├── CivicOffices.cpp               # NEW: clerks (CC4)
├── Intercity.cpp, Newcomers.cpp   # NEW; Newcomers takes AddNewcomer (CC7, CC8)
├── SquareLife.cpp                 # NEW: performers, tips, rain (CC10, CC11)
├── Land.cpp, Streets.cpp          # the strip, the first ring (CC1)
├── TrackLaying.cpp, TrackExtension.cpp, NetworkPlan.cpp            # heights, closed streets (CC13)
└── architect/LabInteriorCivic.cpp # NEW: City Hall's plan; its rules in BuildingStyles.cpp (CC3)
app/
├── CentreLook.hpp/.cpp            # NEW, pure: square, clock faces and hands (CC2, CC5)
├── KitCivic.cpp                   # NEW: City Hall's masses (CC3)
├── StationHall.hpp/.cpp           # NEW, pure: the hall and the ways in it (CC7, CC9)
├── IntercityTrain.hpp/.cpp        # NEW, pure: its pieces (CC6)
├── CityIntercity.cpp              # NEW: draws track, trains, tunnel mouth (CC7)
├── SquareSpots.hpp/.cpp           # NEW, pure: benches, groups, the crowd (CC12)
├── Underground.hpp/.cpp           # NEW, pure: ramps, tunnel, station box, opening (CC14)
├── InspectorSquare.cpp            # NEW (CC12)
└── CityView.cpp, CityTracks.cpp, RouteWalks.hpp, ObjectList.cpp    # call the new files
assets/forma/                      # station_*, intercity_*, monument (CC2, CC6)
tests/
├── CentreTests.cpp, CivicOfficesTests.cpp, IntercityTests.cpp, IntercityTrainTests.cpp, NewcomersTests.cpp,
│   SquareLifeTests.cpp, DeckHeightTests.cpp                        # NEW
├── CentreLookTests.cpp, StationHallTests.cpp, SquareSpotsTests.cpp, UndergroundTests.cpp  # NEW
└── functional/CentreClaims.cpp    # NEW (grows from CC1 on)
```

**Structure Decision**: keep the layout. New modules: `centre`, `intercity`, `newcomers`, `square-life`, `centre-look`, `station-hall`, `underground`. Files marked pure need no graphics card.

## The steps

### CC1 (REQ-302)

(1) Pure moves first, each its own commit with the seed 7 replay: streets and stations out of `City.cpp`; room in `validation`. (2) `Centre.hpp` with the numbers of [centre-geometry](./contracts/centre-geometry.md). (3) Fixed gaps, 4 x 4 for towns, 5 x 5 as the first try of a city, streets that are never left out. (4) `City::centre` with the corners, the interchange and the strip; `LandMap` takes the strip, the square's block and the two civic lots, so nothing is built there until their steps. (5) The dormitory and workshop face the square. (6) The first ring is 230 m. (7) The pattern of stations goes through the interchange, and no line runs on the closed streets (R8); track stays above ground until CC13.
### CC2 (REQ-303)

Paving, trees, benches, lamps and the monument on the square, as plain draws the viewer uses too. The benches' places are kept for CC12.

### CC3 (REQ-304)

(1) `BuildingKind::Civic` and the style. The station and the square have no style of the kit: batches, facade tiles, simple forms, plans and the inside view pass them by, and their own files draw them. Go through the places of R3 that take "not a habitat" for a workplace. (2) A nineteenth style in the kit: rules, masses, a plan with a public hall, offices and a council chamber. `building-kit` is full: new masses go into a file of their own. (3) The facade tiles and the simple form for the levels of detail. (4) The building stands from the first day and belongs to City Hall. Founding, prices, upkeep and sales leave civic rooms alone, and `metro.minBuildings` does not count civic buildings (FR-033).

### CC4 (REQ-305)

`CivicOffice` with its staff rules, places by population each night, hired through `Openings` as any job. Run the balance of the quickstart and write the numbers into the entry. If a new town falls into debt, lower `civic.minClerks` to 1 before touching wages.

### CC5 (REQ-306)

Four faces and their hands from the game's time, lit in the dark, drawn at every level of detail. Links between City Hall's organization page and its building.

### CC6 (REQ-307)

The hall's arches, glass, platforms and stairs, and the train: a nose with a cab, a middle car, doors and wheels, in white and dark blue. Exported, listed in the object viewer with the states the metro train has. The user judges the pictures before CC7.

### CC7 (REQ-308)

(1) `City::intercity`, its track and validation. (2) The timetable: a pure function from the minute to where each train is. (3) The station with its hall as a room. (4) The view: hall, viaduct in the squares of `TrackCells`, trains, the tunnel mouth at the edge of the ground (R6).

### CC8 (REQ-309) and CC9 (REQ-310)

CC8: [newcomers](./contracts/newcomers.md) - `expected`, the two halves, every place that must count held homes, the `Alight` step, validation, the towns of the quickstart. CC9: the points of `Alight` in the hall, from the seat to the door on the street, with a test that no step begins where the one before did not end. Both are pushed together.

### CC10 (REQ-311)

The square as a room to visit: rules, the list `Decide` goes over, rain, a day of closing at midnight. Go through the uses of `IsVenue` (R11). When rain starts, visitors end their visit and go elsewhere. Places on benches and groups that stand and talk, with the ways to them from the street, come in this step too: no robot visits before it has a place to stand. Test: a robot without credits goes there; in rain fewer do.

### CC11 (REQ-312)

Once every ten minutes on a dry evening, with nobody playing, one visitor may begin (`square.performStartPercent`); robots that like synth music are preferred. Watchers gain fun and may tip as they leave, from their budget for the day. Rain, the time or the performer's own plans end it.

### CC12 (REQ-313)

A ring of watchers round the performer, reached on foot from the places of CC10. The page with visitors and the performance. The performer uses clips the robots have; an instrument is not part of this version.

### CC13 (REQ-314)

(1) `DeckAt` in place of `DeckOf`, ramps of three pieces. (2) `AddCrossings` compares heights where tracks meet. (3) The planner: closed streets, no station on a slope, a stop at the interchange, no line that ends there; the same for generated lines. (4) Validation of grades and of heights at crossings. Without a centre the heights are today's, proven by the existing track tests unchanged. Try a ramp in a test before the planner is touched.

### CC14 (REQ-315)

(1) Ramps with their walls and openings, tunnels, the station box with ways up to the square and the station. (2) Trains and riders below ground are drawn only when the station is open. (3) The opening in the ground (R15). (4) Robots keep to the pavements in blocks with a ramp.

### CC15 (REQ-316)

The claims of the quickstart on all seeds, `speed_check.py`, `coverage.py`, the documents, the graph, the trace report, and the user's look in the game.

## Risks

| Risk | Answer |
| --- | --- |
| The planner no longer finds steps with the rules of the centre | The claim `APlannedCityGrowsAGridOfLines` runs in CC1 and CC13 on 20 seeds. |
| A place that ignores held homes gives one home to two robots | One test for each place in the contract; validation refuses it on load. |
| Behaviour tests tied to today's cities fail in CC1 | Expected, since every city changes. Fix the test's scene, never pick another seed. |
| City Hall in debt in a small town | CC4 measures it before anything builds on it. |
| Ramps of up to 11% look steep | The user judges them after CC14; longer blocks would need `blockMaxMeters` above 230. |
