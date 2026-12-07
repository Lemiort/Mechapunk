# Task M: skins (chameleon coverage)

Status: planned on 2026-11-27; nothing done. Reviewed against the code on
2026-12-06 (save version 64, game 0.64.0): anchors and line numbers below
are from that review; check them with `rg` before you edit. Skins are **colours only** and change nothing a
robot can do; that is body parts, task L (done; its file `docs/tasks/L-body-parts.md` is in git history).

Every step has: **Module**, **Depends on**, **Save change**, **Open** (the only
files to read in full), **Do**, **Tests**, **Check**. Do one step, commit, push,
tick it, and stop. No step may change the simulation's results: the seed 7
headless log (`--seed 7 --robots 2000 --days 6 --all`) must stay
byte-identical (guide section 2); the save differs only by the new keys.
No step needs the 40 day run.

## What and why

Every robot looks alike today apart from one accent colour, chosen by
`Accent` in `app/CityViewInternal.hpp`: its gang's colour, or one of eight
colours by id.

A skin is **chameleon coverage**: an e-ink layer on every body part of every
robot (head, torso, both hands, legs). Nothing is bought or installed. The
coverage shows colours, changes them at once and for free, and is matte and
limited to a fixed palette, so it **cannot be camouflage**. What a robot
shows:

1. on shift in a job with a **dress code**, its employer's colours;
2. otherwise its **own colours**, saved and chosen when it arrives;
3. a gang member's own primary colour is its gang's colour.

## Decisions (the user, 2026-11-27)

1. Dress codes: police officers, metro drivers and builders always; a
   corporation's workers where their job has one (offices yes, workshops
   not); venue staff by venue kind.
2. Coverage, not paint, and no stealth. Stealth through body modification is
   a later feature.
3. Basic coverage on all parts for every robot from the start.

## Design fixed for the implementer (2026-11-27)

- **The palette:** 16 colours, the only colours coverage can show. Use them
  in this order, so palette index 0 is the first:
  `0x1F3A93` police blue, `0xE8E8E8` white, `0x2E7D32` metro green, `0xFFC107`
  amber, `0xFF8F00` hi-vis orange, `0x212121` black, `0xB71C1C` red,
  `0x6A1B9A` violet, `0x00838F` teal, `0x9E9D24` olive, `0x5D4037` brown,
  `0x546E7A` steel, `0xF06292` pink, `0x26C6DA` cyan, `0xC0CA33` lime,
  `0x8D6E63` tan.
- **Fixed uniforms** (settings, as palette indices): police 0 and 1, metro
  drivers 2 and 3, builders 4 and 5.
- **Other organizations' colours** are derived, never saved:
  `OrganizationColours(id) = {6 + id % 10, (6 + id / 10) % 16}`. The primary
  then never takes a fixed uniform's colour.
- **Which jobs have a dress code:** the police station, the crew room and the
  site office always do. A workspace does when its building's
  `Building::dressCode` is true. That is a new saved flag, set from the
  workplace type at generation; buildings raised later are false. A venue
  job does when `skin.venueStaffDressCode` (0 or 1, default 1) is on.
- **A gang member's own primary** shows as the palette colour nearest its
  gang's `color` (sum of squared RGB differences, the lowest index on a tie).
  This is derived, not saved.
- **Coverage follows the parts** for free: a lost part (task L) is not drawn,
  and a fitted part shows the robot's colours the moment it is fitted.
  Nothing about coverage is saved.

## Steps

### - [ ] M1a. Own colours are saved state (new module `skins`)

- Module: skins (new: `sim/include/mechapunk/sim/Skin.hpp`, `sim/src/Skin.cpp`,
  `tests/SkinTests.cpp`), plus the save files. Depends on: none. Save
  change: yes.
- Open: `sim/include/mechapunk/sim/World.hpp` (`Robot` only:
  `rg -n "struct Robot" -A 100`), `sim/src/Save.cpp` (top),
  `sim/src/Generation.cpp` (where robots are made, about lines 150 to 184),
  and `World::AddNewcomer` in `sim/src/LifeCycle.cpp` (about line 165; the
  robot is pushed near line 266, next to `body.dominantHand`, which uses
  the same id hash).
- Do:
  1. `Skin.hpp`: `inline constexpr std::array<std::uint32_t, 16> kPalette{...}`
     (the design's list), `struct Skin { std::uint8_t primary{11}; std::uint8_t
     secondary{5}; };`, `std::uint8_t NearestPaletteIndex(std::uint32_t rgb)`
     and `std::array<std::uint8_t, 2> OrganizationColours(EntityId id)` (the
     design's formula on `id.value`).
  2. Add `Skin skin;` to `Robot`. Generation and `AddNewcomer` set it:
     primary `6 + (id * 7) % 10`, secondary `(primary + 5) % 16`. That is a
     hash, so no random draw moves.
  3. Save change without a migration (guide rule 3): `kCurrentSaveVersion`
     and `kOldestSupportedSaveVersion` to the next free version,
     `kGameVersion` with it; replace the fixture
     (`tests/fixtures/saves/vN-city.json`, its README row) and point the
     fixture test in `tests/SaveFixtureTests.cpp` at it.
  4. `ValidateWorldState`: both skin indices below 16 (rule 5).
  5. Add `src/Skin.cpp` to `sim/CMakeLists.txt`, `SkinTests.cpp` to
     `sim_tests` in `tests/CMakeLists.txt`, a module `skins` (`Skin.hpp`,
     `World.hpp`, `Skin.cpp`, `SkinTests.cpp`) to
     `scripts/context_budget.py`, and regenerate the table in
     `docs/MODULES.md`.
- Tests: `NearestPaletteIndex` of each palette colour is its own index; new
  robots have colours in range; a save round trip keeps them.
- Check: build, ctest, seed 7 log byte-identical.

### - [ ] M1b. The dress-code flag (city-buildings)

- Module: city-buildings. Depends on: M1a. Save change: yes (next version,
  no migration, new fixture, as in M1a).
- Open: `sim/src/CityInternal.hpp` (`WorkplaceType`, `kWorkplaceTypes`),
  `MakeWorkplace` and `MakeSeedWorkshop` in `sim/src/CityBuildings.cpp`,
  `Building` in `sim/include/mechapunk/sim/City.hpp` (saved by reflection:
  a new field is written without a `glz::meta` change).
- Do: `bool dressCode{false};` on `WorkplaceType` and on `Building`.
  `MakeWorkplace` copies it. True for "Corp Tower" and "Data Farm"; false
  for "Foundry", "Assembly Line", "Repair Shop" and "Noodle Bar". The seed
  town's workshop, the work yard (`Construction.cpp`) and the metro depots
  (`MetroAuthority.cpp`) stay false.
- Tests: a generated city has dress-code buildings, exactly those of the two
  types.
- Check: build, ctest, seed 7 log byte-identical.

### - [ ] M2. What a robot shows (skins)

- Module: skins. Depends on: M1b. Save change: yes, settings (the recipe in
  guide rule 3: a new group, next version, new fixture).
- Open: `sim/src/Skin.cpp`, `sim/include/mechapunk/sim/World.hpp` (public
  lookups only: `FindRobot`, `Rooms()`, `State()`), `Gang::color` in
  `sim/include/mechapunk/sim/Gangs.hpp`, `sim/include/mechapunk/sim/Settings.hpp`
  and `kEntries` in `sim/src/Settings.cpp`.
- Do:
  1. Settings: a new group `SkinSettings skin` in `SimSettings` (with its
     `operator==` like the others): `policePrimary{0}`, `policeSecondary{1}`,
     `driverPrimary{2}`, `driverSecondary{3}`, `builderPrimary{4}`,
     `builderSecondary{5}`, each 0 to 15, and `venueStaffDressCode{1}`, 0 to 1.
  2. `struct ShownSkin { std::uint8_t primary; std::uint8_t secondary; bool
     uniform; EntityId employer; };` and
     `ShownSkin ShownColours(const World& world, const Robot& robot)`.
  3. The robot is **working** when `activity == Working` and either
     `location == workspace` or it is on patrol (`patrol.IsValid()`: an
     officer on patrol is Working at a venue). Drivers on the line stay
     Working in their crew room in the simulation, so they count.
  4. Its job has a dress code (the design above; the flag is read from the
     workspace's `RoomRef::building`). The colours: a police station uses
     the police settings, a crew room the drivers', a site office the
     builders'; a workspace or venue uses `OrganizationColours` of the
     room's `owner`, which is also `employer`.
  5. Otherwise its own colours; a gang member's primary is
     `NearestPaletteIndex(gang.color)` (gangs: `world.State().gangs`).
- Tests: an officer on shift at the station and on patrol shows police
  colours, and at home its own; an office worker on shift shows its
  corporation's colours; a workshop worker shows its own; a gang member at
  home shows its gang's nearest colour. Find robots the way
  `tests/GangOfficerTests.cpp` (`worksInPoliceStation`) and
  `WorkingCity()` in `tests/CareersTests.cpp` do.
- Check: build, ctest, seed 7 log byte-identical.

### - [ ] M3. The frame carries what robots show (ui)

- Module: ui. Depends on: M2. Save change: no.
- Open: `app/SimulationHost.hpp` (`RobotFrame`), `app/SimulationHost.cpp`
  (`Publish`, which has `world_`).
- Do: `RobotFrame` gains `std::uint32_t skinPrimary, skinSecondary` (as RGB from
  `kPalette`), `bool uniform` and `sim::EntityId uniformOf`, filled by
  `sim::ShownColours(world_, robot)` in `Publish`. Keep `gangColor` and its
  loop until M4 stops using them.
- Check: build, ctest.

### - [ ] M4. The figure is drawn in its skin (rendering, then view-core and view-interiors)

- Module: rendering (`Props.cpp`, with `tests/FigureTests.cpp` in the same
  commit), then view-core (`CityView.cpp`) and view-interiors
  (`CityInteriors.cpp`) for the callers, as separate commits. Depends on:
  M3. Save change: no.
- Open: `app/Props.hpp`, `app/Props.cpp` (`RobotFigure`), `tests/FigureTests.cpp`;
  then the callers (`rg -n "RobotFigure\(|Accent\(" app`: `CityView.cpp`,
  `CityInteriors.cpp`; `Accent` is in `CityViewInternal.hpp`).
- Do: `RobotFigure` takes a primary and a secondary colour in place of
  `accent` (it already takes a `FigureBody`; lost hands are already not
  drawn). Primary: torso, hip and head boxes. Secondary: arms, hands and
  legs. Every other box keeps its colour. Today only the torso and hip take
  the accent. The callers pass the frame's colours. Remove `Accent` and
  `RobotFrame::gangColor` once nothing uses them; the selected-robot
  highlight stays as it is.
- Tests: update `FigureTests.cpp`'s calls; add one that the torso box has
  the primary and a leg box the secondary. Check: build, ctest, `ContextBudget`.

### - [ ] M5. Skins on the robot and organization pages (robot-pages, then inspector)

- Module: robot-pages, then inspector as a second commit. Depends on: M3.
  Save change: no.
- Open: `app/InspectorRobot.cpp` (the gang section, `rg -n "Gang" `), then
  `app/InspectorOrganization.cpp`, and `app/Links.hpp` (`OrganizationLink`,
  `GangLink`).
- Do:
  1. The robot page shows two `ImGui::ColorButton` swatches for its own
     colours (from `sim::kPalette`) and, when in uniform, "in <organization>
     colours, on shift" with `OrganizationLink`. A gang member's primary
     swatch is followed by its `GangLink`.
  2. The organization page shows its two colours (`sim::OrganizationColours`)
     and, in its property list, "dress code" on each room whose job has one.
- Check: build, ctest.

## Not in this task

- Stealth, camouflage, or body modifications that would allow them.
- Coverage that protects, or better coverage to buy.

## Done when

- [ ] M1a-M5 are ticked: robots show their own, gang or uniform colours as
      the rules say, the game and the inspector show it, the simulation's
      results did not change, and the guide's table marks M done.
