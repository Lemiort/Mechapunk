# Buildings and kit

What the generator lays out for buildings: architectural styles, massing and floor plates, the building kit in game, the architect in the sim, rooms from plans, and venue styles.

REQ coverage: REQ-036..REQ-043, REQ-092..REQ-101, REQ-109..REQ-120, REQ-125..REQ-132, REQ-147..REQ-154, REQ-253 (open), REQ-297, REQ-317, REQ-319.

## Implemented rules

- REQ-036 | Every building carries a saved architectural style, chosen by pure StyleOf(kind, id, floors), never a new random draw (the style list was later replaced by REQ-093; Stacked and Staggered removed by REQ-109). | sim/src/CityStyle.cpp, tests/CityStyleTests.cpp
- REQ-037 | Save format v27: migration V26ToV27 writes a "style" key for every building, derivable from the old save's data via StyleOf; an unknown style name fails when the save is read. | sim/src/Save.cpp, tests/SaveFixtureTests.cpp
- REQ-038 | Each style draws its own massing (setbacks, twin shafts, plinth, pitched or sawtooth roof, crown) within the same footprint; picking, open floors and interiors keep working; scaffold stays slabs until finished. | sim/src/architect/BuildingStyles.cpp, tests/MassingTests.cpp
- REQ-039 | Facade rhythm and roof detail per style - window spacing, cornices, parapets, bays, arcade, hash-placed roof clutter; the lit-window rule keeps its old seeding. | app/BuildingWindows.cpp
- REQ-040 | Lights follow buildings: neon signs of later-raised buildings get point lights, removed buildings' lights are recycled, roof beacons light. | app/CityLights.cpp
- REQ-041 | Construction sites set the style at startSite from StyleOf at the final height; the finished building keeps it. | sim/src/ConstructionSites.cpp, tests/SiteStyleTests.cpp
- REQ-042 | The inspector names the style on building and site pages ("a stepped block of 9 floors", "it will be a sawtooth yard of 5 floors"). | app/Inspector.cpp, tests/CityStyleTests.cpp
- REQ-043 | The statistics Property tab counts buildings per style, habitats and workplaces apart, from the frame's city; no saved counter. | app/Statistics.cpp
- REQ-092 | One building description - its floor plates - is read by the simulation, the outside, the interiors and the robots' ways, so inside and outside always agree. | sim/src/architect/PlanRooms.cpp
- REQ-093 | Ten saved styles (Slab, Setback, Terraced, Gallery, Stacked, Staggered, PointTower, Skyscraper, TwinTowers, Shed) picked by hash; old styles gone; workplaces are never TwinTowers (Stacked and Staggered removed by REQ-109). | sim/src/CityStyle.cpp
- REQ-094 | The floor shape sets the rooms: a smaller floor holds fewer homes or workspaces; a home class that does not fit falls to the next smaller one. | sim/src/architect/PlanRooms.cpp
- REQ-095 | Generation fills floors by plate: a workplace's height is the lowest whose plates hold its workspaces; the seed town's dormitory always has the dorm style (REQ-125). | sim/src/CityBuildings.cpp
- REQ-096 | The core (West or Middle) is the same on every floor, with the lobby door in its street wall; plant floors hold machines; ground floors are full (stores, lobby). | sim/src/architect/PlanRooms.cpp
- REQ-097 | Exteriors come from plates: massing runs, style facades (ribbon, punched, curtain glass, fins, louvres) and roofs (parapets, terraces, machine rooms, crowns, roof lights on the Shed, a sawtooth Factory). | app/BuildingKitInternal.hpp, app/BuildingOrnaments.cpp
- REQ-098 | Interiors come from plates: core at its place, corridors, windows per bay aligned to the facade, homes per side, penthouses, galleries, plant floors; ways out take the core's place. | app/FloorRooms.hpp
- REQ-099 | The cutaway: opening a building draws the floors below as shells and the open floor's slab by its plate, nothing above; the city view draws no interiors. | app/BuildingLab.cpp, app/CityInteriors.cpp, tests/InteriorCutTests.cpp
- REQ-100 | [retired-save] Save format v64: plates and styles saved, kOldestSupportedSaveVersion 64, fixture v64-city.json; ApartmentsPerFloor replaced by HomesOn(PlateOf(...)). | sim/src/architect/PlanRooms.cpp
- REQ-101 | A newcomer with population.newcomerInterests above the number of interests no longer loops forever. | sim/src/LifeCycle.cpp
- REQ-109 | [retired-save] The Stacked and Staggered building styles are removed; old saves stop loading (no migration, rule 3). | sim/include/mechapunk/sim/Save.hpp
- REQ-110 | [retired-save] Save format v68: save version 68, kOldestSupportedSaveVersion 68, game version 0.68.0; fixture replaced. | sim/include/mechapunk/sim/Save.hpp
- REQ-111 | Every game building is described as kit params (KitOf): style mapped, 26 x 22 lot, seed id, 3.2 m floor height constant, interiors off. | sim/src/architect/BuildingPlan.cpp, tests/BuildingPlanTests.cpp
- REQ-112 | Style mapping: habitat-with-dorms -> LabStyle::Dorm; home styles keep their names; workplaces Shed and Skyscraper keep theirs, all others -> OfficeTower. | sim/src/architect/BuildingPlan.cpp, tests/BuildingPlanTests.cpp
- REQ-113 | The street doors stand where the robots of the plan step out: the front door at the lobby door (CoreMiddle of the core), and one for every ground-floor shop, home and hall that opens on the street. Each is built into the wall: an opening clear of pillars, with a frame and one leaf (two at the front door); in a glass front, the steel of glass leaves stands through one pane that goes on beside and over the door, so one room shows behind both. They show outside and, whole, in the open ground floor. | app/StreetDoor.cpp, app/StreetFront.cpp, app/BuildingDoors.cpp, app/PlanWays.cpp, sim/include/mechapunk/sim/architect/KitPlan.hpp
- REQ-114 | Style rules widened: 26 x 22 lots, 1-40 floors (skyscraper from 16, twin towers from 8, deck access to 16, sheds to 3); terrace no shallower than 12 m. | sim/src/architect/BuildingStyles.cpp
- REQ-115 | Determinism: the same building gives the same kit pieces twice; no piece lies outside the 26 x 22 footprint by more than 2 m (blade signs hang 2 m out). | tests/BuildingPlanTests.cpp
- REQ-116 | The city view draws closed buildings with the lab's kit pieces (GenerateBuilding replaces MassingBlocks/AddFacade/AddRoof), all of them only near the camera: without trim beyond 110 m and as a simple form beyond 440 m (REQ-286, REQ-288, REQ-289); opened buildings (cutaway) and construction sites stay as they were at every distance. | app/CityMassing.cpp, app/BuildingBatches.cpp
- REQ-117 | Piece colours, neon, lit windows and ornament fitting are shared by lab and view (KitLook); draws are instanced per mesh and material, built once per finished building, apart for its trim; far buildings are joined by districts of 400 m instead (REQ-289). | app/KitLook.hpp, app/BuildingBatches.hpp, tests/BuildingPlanTests.cpp
- REQ-118 | Lit windows at night come from a hash of building, floor and piece index, as the old AddFacade did; the simple form lights the same windows through the window map (REQ-288). | app/KitLook.cpp, app/WindowMap.cpp
- REQ-119 | The architect (style rules, massing, floor plans: PlanInterior, PlanWorkInterior, LabStyle, StyleRules, KitParams) lives in the sim library at sim/architect/, usable by the sim without any app/ or glm dependency. | sim/include/mechapunk/sim/architect/KitPlan.hpp, sim/include/mechapunk/sim/architect/LabPlan.hpp
- REQ-120 | [historical-proof] Pure move, no behaviour change: the architect's piece output is byte-identical (SHA256 match, 18 styles, seeds 1-3) and the seed 7 replay is byte for byte identical. | sim/src/architect/BuildingStyles.cpp, sim/src/architect/LabInteriorPlan.cpp
- REQ-125 | The dormitory is a building style (saved "dorm", named "dormitory"); only the seed dormitory wears it and StyleOf never picks it. | sim/include/mechapunk/sim/City.hpp, sim/src/CityBuildings.cpp
- REQ-126 | [retired-save] Save format v70: the seed dormitory saves "dorm"; fixture v70-city.json. | sim/src/Save.cpp, tests/SeedTownTests.cpp
- REQ-127 | Homes and stores come from the architect's plan; every room saves its unit index; class, rent, capacity and names follow the plan's units (Studio/OneBed/TwoBed/ThreeBed/DormRoom map to market classes). | sim/include/mechapunk/sim/City.hpp, sim/include/mechapunk/sim/architect/PlanRooms.hpp
- REQ-128 | [retired-save] Save format v71: rooms save their unit index; fixture v71-city.json. | sim/src/Save.cpp, tests/SaveFixtureTests.cpp
- REQ-129 | Ground-floor shop units become stores by the generation's rotation; the rest stand as ownerless, empty VacantStore "Empty Unit" rooms until a chain opens them (exempt from no-owner and capacity checks). | sim/include/mechapunk/sim/City.hpp, sim/src/CityBuildings.cpp
- REQ-130 | Construction-site habitat demand comes from the housing market (per class, 10 + 90 x the share of homes let, World::HomeDemand); generated habitats use the fixed mix {40, 30, 20, 10}. | sim/src/CityBuildings.cpp, sim/src/HousingDemand.cpp
- REQ-131 | Workspaces: open zones (Office, Workshop, Production, Market, Racks, Ward) become rooms, capacity = zone area / deskArea (city.deskAreaSquareMeters, default 8, range 4-20), clamped 2-40; workplace height is the least holding the jobs. | sim/include/mechapunk/sim/architect/PlanRooms.hpp, tests/CityWorkplacesTests.cpp
- REQ-132 | [retired-save] Save format v72: plan-based workplaces (fixture v72-city.json); the sim's plates (BuildingForm) are deleted, and the settings city.towerJobs, city.workspacesPerFloor, construction.workspacesPerFloor and construction.workspacePlaces are removed. | sim/src/Save.cpp, sim/src/Settings.cpp, tests/CityWorkplacesTests.cpp
- REQ-147 | City blocks grow from 80 m to 140 m so the big venue styles fit their corner plots; only newly generated cities rescale. | sim/include/mechapunk/sim/City.hpp, tests/CityStreetTests.cpp
- REQ-148 | Six venue styles - mall, mini-market, police station, hospital, warehouse, factory - stand as workplace types in the lab's venue style at their own floors and least lots. | sim/src/CityWorkplaceTypes.hpp, tests/CityVenueStyleTests.cpp
- REQ-149 | A venue lot whose least width passes the 32 m corner stands at its least; validation allows it while other styles keep the corner cap. | sim/src/architect/BuildingPlan.cpp, tests/CityVenueStyleTests.cpp
- REQ-150 | Cinema and theater are standalone venue buildings (BuildingKind::Venue) with their own room kinds and venue rules; robots visit them and their staff work a shift. | sim/include/mechapunk/sim/City.hpp, sim/src/Venues.cpp
- REQ-151 | A city raises a pair of cinema/theater buildings per 2500 residents (at least one each; none in a seed town). | sim/src/City.cpp
- REQ-152 | Save format v77: six venue building styles added before "dorm"; the v77 fixture loads and round-trips. | sim/include/mechapunk/sim/City.hpp
- REQ-153 | Save format v78: BuildingKind::Venue, the cinema/theater styles and room kinds added; the v78 fixture loads and round-trips. | sim/src/Save.cpp
- REQ-154 | The view draws venue buildings: the cutaway binds rooms to halls, a coreless ground-floor hall walks straight to the street, venue buildings glow amber and the inspector says "Venue". | app/CityView.cpp, app/PlanWays.cpp
- REQ-297 | A ground-floor shop's neon sign (or its "to let" board) hangs centred over the shop's own door, above the glass and before any canopy there, turned with the building; shops that share an entrance have theirs in a row along the front. | app/ShopSigns.cpp, app/CityMassing.cpp
- REQ-317 | An office floor is rooms, not one open hall: every open Office zone above a ground floor's street side keeps a way along its inner sides and is cut into rows of rooms along inner corridors - private offices, team bays, meeting rooms, a kitchen, toilets - in every building with office floors, City Hall among them. The zone itself, its jobs and the saves stay as they were. A seat stands for every job at the default desk area, but in corners of under four jobs or 2.6 m; a robot's way runs through its room's door and the corridors, never through a wall. A zone under two rooms' size, or whose rooms no way would reach, stays open; a strip too narrow for pods has a line of desks. The rooms are not places of their own: which robot sits where is as before. | sim/src/architect/LabInteriorOffices.cpp, app/LabInteriorOfficeRooms.cpp, app/PlanDetours.cpp, tests/OfficeFloorsTests.cpp
- REQ-319 | The glass before a space of several storeys looks into one painted hall, not a room a storey: City Hall's entrance (grand stair, emblem, galleries), the mall's atrium (balconies, shops, escalators), the cinema's foyer (counter, posters, neon) and the theater's lobby (double stair, curtains, chandeliers), which has glass from floor to ceiling between its columns. All panes of a front share one floor and ceiling, also beside doors and an open floor; the halls are always lit and show at every distance. Seen only: the simulation and saves are as before. | app/HallGlass.hpp, app/KitHalls.cpp, assets/shaders/InteriorWindow.fsh, tests/HallGlassTests.cpp

## Open and paused steps

#### REQ-253 (Open): V1 - Halls of a venue building in one function

- Status: Open (planned, dispatchable)
- Module(s): game-kit (the code lands in `sim/include/mechapunk/sim/architect/PlanRooms.hpp`, `sim/src/architect/PlanRooms.cpp` and `sim/src/CityBuildings.cpp`)
- Save change: no
- Depends on: nothing
- Do: (1) In `PlanRooms.hpp`, namespace `sim::construction`, declare `[[nodiscard]] std::vector<sim::Room> VenueHallsOf(const sim::Building& building, sim::RoomKind kind, sim::EntityIdAllocator& ids);` with a comment: the rooms of a cinema's screens or a theater's auditorium, read off the building's plan (`PlanInterior(WorkplacePlanParams(building))`). (2) Define it in `PlanRooms.cpp` by moving the loop out of `MakeVenueBuilding` unchanged: for each plan floor below `building.floors`, each Open unit of the hall space (`LabSpace::Cinema` for a cinema, `LabSpace::Auditorium` otherwise), a room named "<building.name> Hall <n>", kind `kind`, that floor, capacity area/10 rounded and clamped to the kind's `FindVenueRules(kind)` min and max, `unit` set; ids are allocated in the same order as before. (3) `MakeVenueBuilding` sets `building.rooms = construction::VenueHallsOf(building, kind, ids);` after the lot is set.
- Tests: none new; `CityVenues.ACinemaAndATheaterStandAsVenueBuildings` (tests/CityVenueStyleTests.cpp) covers it.
- Check: build, ctest; the quick run is byte-identical to the one before the step (`--seed 1 --robots 2000 --days 6 --quiet`, compare the whole output).
- Open files: `sim/include/mechapunk/sim/architect/PlanRooms.hpp`, `sim/src/architect/PlanRooms.cpp`, and in `sim/src/CityBuildings.cpp` only `MakeVenueBuilding` (`rg -n "MakeVenueBuilding" -A 50 sim/src/CityBuildings.cpp`).
- Audit note (2026-12-22): scope unchanged, re-read against save v83 - the hall loop is still inline in `MakeVenueBuilding` (sim/src/CityBuildings.cpp) and `VenueHallsOf` does not exist; V's decisions 1-7 live in docs/DECISIONS.md. The covering test's suite is `CityVenues` (tests/CityVenueStyleTests.cpp), not `CityVenueStyle`.

## Balance observations

- After the venue styles lengthened walks (city blocks grew from 80 m to 140 m), robots ending a fortnight with a need at zero rose from 27 to 100 of 300 (seeds 1-12) - worth a balance look.

## Pending user checks

- User to check the building styles in the game (I2-I7 not seen; I2's roof tilt signs on gabled slopes and sawtooth teeth follow glm's right-handed rotation).
- User to check every style outside and opened, by day and night and both facings (nothing of R2-R4 has been seen on screen yet).
- User to look at the kit in the game (S0-S2 not yet seen; S3's move is invisible by design).
- User to look at the venue styles in the game.
