# Robots and bodies

Robot behaviour and needs, body parts and injuries, items and belongings, and the level-of-detail tick rhythm.

REQ coverage: REQ-056..REQ-067, REQ-089..REQ-091, REQ-102..REQ-108, REQ-262 (open), REQ-263 (paused), REQ-369, REQ-370.

## Implemented rules

- REQ-056 | Every robot has five saved body parts - head, torso, left hand, right hand, legs - each with a condition 0-1000 plus a lost flag. | sim/include/mechapunk/sim/Body.hpp, tests/BodyTests.cpp
- REQ-057 | Head and torso condition is capped by wear (max(0, kMaxWear - wear)) and mended back in hospitals, wherever wear grows or is taken away. | sim/src/Body.cpp, tests/BodyTests.cpp
- REQ-058 | A robot is scrapped at midnight when its head or torso reaches 0; hands and legs never scrap. | sim/src/LifeCycle.cpp, tests/LifeCycleTests.cpp
- REQ-059 | Walking wears the legs (body.legWearPerHundredMinutes); shifts wear the hands, the dominant hand more (body.handWearPerShift, dominantHandPercent). | sim/src/Arrivals.cpp, tests/BodyTests.cpp
- REQ-060 | Fights, black-market bad parts and robberies hurt one part chosen by (id + tick) % 5, so no random draw moves; an arrest hurts nobody. | sim/src/Body.cpp, tests/BodyTests.cpp, tests/StagedCrimeTests.cpp
- REQ-061 | Leg condition sets speed: slow below slowLegsCondition, broken legs metro-only, lost legs crawl to hospitals and clinics only. | sim/src/Body.cpp, tests/BodyTests.cpp
- REQ-062 | Work needs hands: each workplace has handsNeeded; too few working hands costs body.missingHandPenalty performance points per shift. | sim/src/Careers.cpp, tests/BodyTests.cpp
- REQ-063 | A damaged head worsens talks (bond divisor) and punctuality (extra late minutes); a damaged torso raises the activity charge drain. | sim/src/Social.cpp, tests/BodyTests.cpp
- REQ-064 | Held items (Shopping, Parcel, Baton, Tool) are saved state; free hands limit picking up; robots drop items at home, and clock in and out at stations and sites. | sim/src/Body.cpp, tests/BodyTests.cpp
- REQ-065 | Repairs: a hospital's treatment ward mends the whole body, its outpatients' ward the worst of hands and legs only; lost parts are replaced new in the treatment ward or at a clinic (REQ-370); torso surgery in the treatment ward when wear passes surgeryWear. | sim/src/BodyRepairs.cpp, tests/BodyTests.cpp
- REQ-369 | Hospitals do the repairs (user, 2027-01-02: "hospitals should replace repair shops"). Five in seven of a hospital's rooms are patients' wards, open day and night with three shifts of staff: treatment wards (100 credits, 60 to 120 minutes: condition, wear, the whole body, surgery, new parts) and outpatients' wards (30 credits, 30 to 60 minutes: condition, hands and legs), every third ward, at least one of each. The other rooms are workspaces as before. There are no repair shops. A new city has a bed for every seven robots (`kResidentsPerBed`) and one hospital at least, raised before its other workplaces, which keep at least half of the jobs; a seed town has one with its laboratories and two small wards, the other wards empty. An empty ward opens again as the dearer kind when that is in demand, or as a workspace when many are out of work; the city's last ward of each kind never closes, nor does one with anybody in it at midnight, its night staff included. Patients lie in the beds, staff stand beside them. Over 40 days at 10,000 robots (seeds 1 to 3) 434 to 481 robots were scrapped, 511 to 577 with the repair shops and clinics before. Save version 105 | sim/src/CityFitOut.cpp, sim/src/CityBuildings.cpp, sim/src/Venues.cpp, sim/src/Units.cpp, sim/src/BodyRepairs.cpp, app/FloorRooms.cpp; tests/HospitalTests.cpp, tests/BodyTests.cpp, tests/SeedTownTests.cpp, tests/PlaceRulesTests.cpp; specs/023-care-and-malls
- REQ-370 | Clinics fit parts, the black market sells them (user, 2027-01-02: "Clinics will install whatever patient brings"). A lost hand or lost legs are replaced at a clinic with the part the robot brings, for the visit's fee, else with one of the clinic's few for `body.reservePartPrice`, more than a hospital's new one; it mends nothing, and sends away free whom it cannot help. The black market sells a scrapped robot's part (`usedPartPrice`) and fits none: the robot carries it (`ItemPlace::Kept`, in no hand) to a clinic, and if it is scrapped first the part is sold on. The market still does its cheap patch-ups, some with a dodgy part (REQ-060). A city has a clinic for every 2,500 robots, one at least, and its last never closes. Robots lose a limb only when it is hurt down to 0, which did not happen once in 40 days at 10,000 robots, so clinics have next to no patients | sim/src/BodyRepairs.cpp, sim/src/TradeParts.cpp, sim/src/Outings.cpp, sim/src/Arrivals.cpp, sim/src/City.cpp; tests/BodyTests.cpp, tests/TradeUseTests.cpp, tests/HospitalTests.cpp; specs/023-care-and-malls
- REQ-066 | The robot page has a Body section (the parts, their condition and what the hands hold); statistics count injuries, partsLost, partsFitted and torsoSurgeries. Not shown for now: limps, missing hands, held items and dents on the robots in the city, which are drawn from parts (REQ-284). | app/InspectorRobot.cpp, tests/BodyListsTests.cpp
- REQ-067 | Save formats v42-v51: the body, held items, the injured memory kind and body day-counters are saved; body settings groups; validation refuses uncapped or broken states. | sim/src/Validation.cpp, tests/ValidationTests.cpp
- REQ-089 | Needs update every 30 minutes for every robot; effects stay written per ten minutes, with kPeriodScale (3) multiplying them in Apply, ward wear repair and MendParts, so day totals are equal. | sim/src/World.cpp, sim/src/WorldInternal.hpp
- REQ-090 | Decide scores outings in kScoringPeriod (10) units; talks keep their ten-minute rhythm (kSocialPeriod). | sim/src/Outings.cpp, sim/src/World.cpp, sim/src/WorldInternal.hpp
- REQ-091 | A fight can no longer push wear past kMaxWear. | sim/include/mechapunk/sim/World.hpp, sim/src/Gangs.cpp
- REQ-102 | Items are data: 16 kinds - plates, cups, bottles, meals, snacks, coolant, batteries, wrench, welder, scanner, baton, knife, pipe, pistol, bag, parcel - with material, quality, condition, wear and price; consumables stack. | sim/include/mechapunk/sim/Items.hpp
- REQ-103 | Wear and price follow the kind's table times material and quality multipliers; names decorate Dwarf Fortress style ("+fine glass cup+", "12 ceramic plates"). | sim/src/Items.cpp
- REQ-104 | Save format v65: the items settings group - nine stocking targets (cups, bottles, plates, meals per seat, shop goods, home plates and cups, drinks per bottle, fineEvery) - saved with the city. | sim/include/mechapunk/sim/Settings.hpp
- REQ-105 | Save format v66: the city's items are saved (WorldState::items, sorted by id) with their enums named in the save. | sim/include/mechapunk/sim/World.hpp, tests/SaveFixtureTests.cpp
- REQ-106 | StockCity stocks every home, venue, workspace, site office, treatment ward, clinic, police station and black market with stock and tools; qualities are drawn from a fixed item stream, 5% junk to 1% exceptional. | sim/src/CityStocking.cpp, tests/ItemTests.cpp
- REQ-107 | Every new city starts stocked (World::Generate calls StockCity); a newcomer's apartment gets its plain plates and cups without a draw. | sim/src/Generation.cpp, sim/src/LifeCycle.cpp
- REQ-108 | Save format v67: items draw ids from their own saved counter at 2^48, so stocking never shifts existing entity ids. | sim/include/mechapunk/sim/World.hpp, tests/SaveFixtureTests.cpp

## Open and paused steps

#### REQ-262 (Open): Z7 - A robot rests its full six hours however long the way home was

- Status: Open (planned, dispatchable)
- Module(s): behaviour (sim/src/Behaviour.cpp)
- Save change: no
- Depends on: nothing
- Context: found during the staged tests - a robot came home 340 minutes before it left for work, not 360. The one-minute-late arrival was fixed in Z6 (REQ-180, commit 406cb00: PlanTrip rounds the walk up once with the doors' seconds in). What remains: `LatestHomeTick` (`sim/src/Behaviour.cpp`) sets when a robot must be home from `MaxCommuteLead`, an ESTIMATE of the trip (`World.hpp`'s `PlanRoute` comment: its arrival "may be later than the estimate"); when the real trip home is longer (stairs in a tall tower, a full train) it arrives late and still leaves at `commuteAt`.
- Do: leave for home by the latest tick minus the trip home as the route planner would plan it NOW (`PlanRoute` from the venue), not the estimate, so the robot is home by `LatestHomeTick`; widen the seed loop only if a failure reproduces on a seed the current loop does not cover.
- Tests: `StagedLife.WorkersClockInOnTimeAndRestBeforeEveryShift` (tests/StagedLifeTests.cpp) - runs seeds 1-10 via `staged::ForEachSeed` and passes; after the fix it must still pass, and the loop widens only on a reproduced failure.
- Check: build, ctest, the quick run.
- Open files: `sim/src/Behaviour.cpp` (`LatestHomeTick`, `MaxCommuteLead`, `PlanAtHome`), and the two call sites where a visit decides to leave for home: `sim/src/Outings.cpp` and `sim/src/Arrivals.cpp`.
- Audit note (2026-12-22): anchors re-verified - the old `World.RobotsRestBeforeEveryShift` test and its seed 3/9-of-16 story are gone; the staged test above is the current one and passes.

#### REQ-263 (Paused): P - items (the plan to make a plan)

- Status: Planned - paused; no steps to dispatch. How items are made, brought and used is carried out by REQ-322 to REQ-327 (`goods-and-trade.md`) since 2026-12-30; dropped body parts and clothes are what is left here.
- Module(s): items (module `items`: `sim/include/mechapunk/sim/Items.hpp`, `sim/src/Items.cpp`); the later plan will add more (the old plan named item-uses, item-lists, and pages)
- Save change: no (planning only)
- Depends on: nothing dispatchable; the re-plan waits for the city's buildings and rooms to settle - after task S, at least S7 (done).
- What exists (P0-P2c, done - REQ-102..REQ-108, in this domain too): `sim/include/mechapunk/sim/Items.hpp`, `sim/src/Items.cpp` (module `items`): an item's kind, material, quality and place; the `items` settings group; items are saved with the city. `StockCity` stocks every new city (the v68 fixture holds about 550), and arriving robots bring theirs (`sim/src/LifeCycle.cpp`). Venues, homes, shops, clinics and makers use them since REQ-322 to REQ-327, and every robot's body parts and suit are items too (REQ-279).
- Decision: keep the items. Do not finish the old steps P3-P13 as they stand. Items belong to a much later, larger plan: how items are produced and distributed (factories and workshops making them, transport, stores' stock, robots buying, using, wearing out and throwing them away). Robots' belongings may also become selectable then.
- Plan to make a plan (when the city's buildings and rooms have settled - after task S, at least S7, done): (1) re-read the old plan from git history and keep what still fits (validation on load, what a robot holds, venues using stock, tools, batteries, weapons, item props, pages); (2) check it against what S4-S7 changed: rooms now come from the architect's units, buildings have lots, buildings can be demolished (items in a demolished building must go somewhere); (3) design where items come from and how they move, with the user, before cutting steps.
- To plan with it (user 2026-12-27): robots dropping body parts and clothes in a room or elsewhere, each drawn as an object of its own. The drawing comes with the object viewer (REQ-295); left for this plan are the item's place and position, and the rule of REQ-279 that every robot has one part in each slot.
- Pointers: the full first plan with steps P0-P13 is in git history: `git show e400599^:docs/tasks/P-items.md`.

## Pending user checks

- User to check the robot page's Body section in the game (it was not looked at).
