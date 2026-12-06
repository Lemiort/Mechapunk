# Task P: items (plates, bottles, food, batteries, tools, weapons)

Status: planned on 2026-11-29, nothing done. Reviewed against the code on
2026-12-06 (save version 64, after tasks N, O, R and E2): anchors and line
numbers below are from that review; check them with `rg` before you edit.
Steps that change saved state take the next free save version and raise
`kOldestSupportedSaveVersion` with it (no migrations). Two steps with a save
change never run at the same time. Settings follow the guide's recipe.

Every step has: **Module**, **Depends on**, **Save change**, **Open**, **Do**,
**Tests**, **Check**. Do one step, commit, push, tick it, and stop. Steps that
change results say so; all others leave the seed 7 headless log
byte-identical. Checks: the guide's section 2. The quick run
(`--seed 1 --robots 2000 --days 6 --quiet`, compared with the same run before
the step) is enough for steps that change results; only P8 asks for a long
run, for the crime balance of P5 to P8 together.

**Needs are updated every 30 minutes** (`kNeedPeriod`, task E2): a setting
"per period" is written per ten minutes and multiplied by `kPeriodScale`
where it is applied, as `World.cpp` does for the other effects.

**Leaving home** has one hook for every step that needs it (P7, P8):
`World::StartWalk` (`sim/src/Walks.cpp`) when `robot.location ==
robot.apartment`. Coming home is `Arrive` at the apartment.

**The settings files**, in a step's Open list, means one group of
`sim/include/mechapunk/sim/Settings.hpp` as the pattern
(`rg -n "struct MetroSettings" -A 14 sim/include/mechapunk/sim/Settings.hpp`)
and its entries (`rg -n "MECHAPUNK_SETTING\(metro" sim/src/Settings.cpp`), never
the two whole files (the settings module is 17k tokens).

## What and why

A robot can hold four kinds of thing today (`HeldItem` in `Body.hpp`:
shopping, a parcel, a baton, a tool), and nothing else in the city is a thing:
a bar serves drinks from nowhere, a diner meals from nowhere, a workshop works
without tools, a robber robs with bare hands. The goal of the game is Dwarf
Fortress detail, and in Dwarf Fortress every mug, every meal and every axe is
an object with a material, a quality, a maker, a wear and a place.

This task makes things **items**: saved objects with a kind, a material, a
quality, a condition, an owner and a place (a room, a robot's hand, or inside
another item such as a shopping bag). Venues hold equipment and stock, and
use them up, break them and run out; workers need their job's tool; robots
own crockery at home, carry spare batteries, buy and carry goods home;
gang members carry weapons that make robberies and fights worse; officers'
batons are the police station's. Every item can be inspected, and the figure,
the tables, the shelves and the counters show the items that are really there.

**Phase 1 (this task)** layers items on today's money: a visit's price buys
the drink, the meal or the goods, and venues are restocked out of the
supplies they already pay (`World::PaySupplies` in `Money.cpp`). **Phase 2
(task Q)** makes them: workplaces turn materials into items, robots haul them
between buildings, and the abstract supply market shrinks to raw materials.

## Decisions (the user, 2026-11-29)

1. Items layer on today's money flows first; production chains and hauling
   come later, in task Q.
2. Dwarf Fortress is the reference: material, quality, maker, wear, and every
   item a page of its own.
3. New meshes where they help: items get prop models, the renderer gains
   round shapes, and any prop can be replaced by a model file later (the
   user may have a 3D-modelling model make them).

## Design fixed for the implementer (2026-11-29)

- **Durables are single items, consumables are stacks.** A battery, a tool, a
  weapon, a bag or a parcel is one `Item` with its own condition and, later, its
  own maker. Plates, cups, bottles, meals, snacks and coolant are a **stack**:
  one `Item` with a `count` of identical items (same kind, material, quality,
  owner and place); a stack's `condition` is that of the one in use, and when
  it reaches 0 that one breaks and `count` falls by one at full condition again.
  This keeps a city of 10000 robots at about 30 000 items.
- **Kinds** (the table goes in `Items.cpp` as `kItemRules`):

  | Kind | Stack | Materials | Base price | Wear per use | Used by |
  | --- | --- | --- | --- | --- | --- |
  | Plate | yes | ceramic, plastic, steel | 4 | 3 | diners and noodle bars, homes |
  | Cup | yes | glass, ceramic, plastic | 3 | 5 | bars, homes |
  | Bottle | yes | glass, plastic | 6 | - (drunk) | bars: one bottle pours `items.drinksPerBottle` |
  | Meal | yes | synthfood | 5 | - (eaten) | diners and noodle bars |
  | Snack | yes | synthfood | 2 | - (eaten) | shops: eaten at home, fun |
  | Coolant | yes | plastic | 3 | - (used) | shops: used at home, condition |
  | Battery | no | copper, carbon | 60 | 5 a charge | robots; shops sell them, the black market junk ones |
  | Wrench | no | steel | 25 | 4 a shift | assembly lines, repair shops, building sites |
  | Welder | no | steel, copper | 80 | 4 a shift | foundries |
  | Scanner | no | carbon | 120 | 2 a shift | clinics, data farms |
  | Baton | no | carbon, steel | 30 | 10 a fight | police stations |
  | Knife | no | steel | 20 | 10 a fight | the black market, gangs |
  | Pipe | no | steel | 5 | 10 a fight | the black market, gangs |
  | Pistol | no | steel | 300 | 10 a fight | the black market, gangs |
  | Bag | no | plastic | 1 | - | holds what a shop sells |
  | Parcel | no | plastic | 1 | - | holds what the black market sells |

- **Materials**: `Plastic, Glass, Ceramic, Steel, Copper, Carbon, Synthfood`.
  A material multiplies wear: glass 2, ceramic 1.5, plastic 1, steel 0.5,
  copper 0.7, carbon 0.6, synthfood 1 (as integer percent in the table).
- **Quality**, Dwarf Fortress's ladder: `Junk, Plain, Fine, Superior,
  Exceptional, Masterwork`. Price multiplier 50, 100, 150, 200, 300, 500
  percent; wear multiplier 200, 100, 80, 60, 40, 25 percent. Names decorate as
  Dwarf Fortress does, in ASCII because the UI font has no `☼`: `xjunk steel
  knifex`, `steel knife`, `+steel knife+`, `*steel knife*`, `=steel knife=`,
  `@steel knife@`.
- **No new random draws at run time.** Generation may draw from
  `Pcg32::FromSeed(seed, kItemStream)` (a fixed stream, rule 1); everything that
  happens later picks by `(item id or robot id + tick) % n`, as task L did, so
  `state_.random` does not move and the city's story stays the same where items
  change nothing.
- **Restock is paid for already.** Each night a venue or workplace is
  restocked up to its target, times the share of today's supplies its owner
  could pay (`books.supplies` against `revenue * supplyPercent / 100`, at most
  1): an owner in debt that skipped its supplies runs short. No credit moves
  for it, so the economy adds up exactly as before (guide rule 2). New stock
  is plain quality and of the kind's first material, except that every
  `items.fineEvery`-th item (by id) is fine.
- **Places**: `ItemPlace::Room` (`where` is a room), `Held` (`where` is a robot;
  `Robot::held` lists the item ids in hand order), `Inside` (`where` is a bag or
  parcel item). An item is never in two places; an item's owner is a robot
  or an organization.

## Budget and order

`World.hpp` is 8k tokens and in most sim modules: this task adds
`std::vector<Item> items;` to `WorldState` and changes the type of
`Robot::held`, nothing more; every new type lives in
`sim/include/mechapunk/sim/Items.hpp` and every rule in its own new file.
The world module is at 23.5k: step P0 makes room.

Order: P0, P1, P2, P3, P4, P5, P6, P7, P8, P9, P10, P11, P12, P13. P9 to
P11 (meshes and drawing) may run beside P5 to P8, which are simulation only,
once P4 is done. P2 and P4 are cut smaller (P2a/P2b/P2c, P4a/P4b/P4c), P9 and
P12 into one commit per module.

## Steps

### - [x] P0. Make room: a robot's arrival in its own file (world)

- Done 2026-12-06: `Act` and `Arrive` moved unchanged into
  `sim/src/Arrivals.cpp`, registered as the module `arrivals`, and
  `docs/MODULES.md` regenerated (its stale tables came up to date too).
  No helper of `Behaviour.cpp` was needed in `WorldInternal.hpp`: every
  function there is a `World` member declared in `World.hpp`. Pure move:
  the seed 7 log and save are byte-identical, all 361 tests pass.

- Module: world (24.7k of 25k on 2026-12-06). Depends on: none. Save change: no.
- Open: `sim/src/Behaviour.cpp` (`World::Act`, about lines 28 to 73, and
  `World::Arrive`, about lines 74 to 214), `sim/CMakeLists.txt`,
  `scripts/context_budget.py`.
- Do: move `World::Act` and `World::Arrive`, unchanged, into a new
  `sim/src/Arrivals.cpp` (first line: what it holds). Both move because the
  shop and black-market pick-ups are in `Act`'s `Visiting` case, not in
  `Arrive`, and P4 changes both. Register a module `arrivals`: `World.hpp`,
  `sim/src/WorldInternal.hpp`, `sim/src/Arrivals.cpp`, `tests/WorldTests.cpp`.
  Helpers of `Behaviour.cpp` that both files need go into `WorldInternal.hpp`
  as `inline`. Regenerate `docs/MODULES.md`.
- Check: build, ctest, the seed 7 log and save byte for byte.

### - [x] P1. Items as data (new module `items`)

- Done 2026-12-06. Module `items`: `Items.hpp`, `Items.cpp`, `ItemTests.cpp`
  (registered in both CMakeLists and `context_budget.py`, `docs/MODULES.md`
  regenerated). The quality ladder follows the design section's fixed names
  (`xjunk steel knifex`, `steel knife`, `+steel knife+`, ...): the quality is
  its marks, not a word, except junk's; this step's `"+fine glass cup+"`
  example does not carry a word, so the design section won. Wear truncates
  (a steel cup wears 2, not 2.5 rounded), and a kind that wears never wears
  less than 1. Nothing calls the module yet: no save change, the seed 7 log
  and the quick run are untouched.

- Module: items (new: `sim/include/mechapunk/sim/Items.hpp`, `sim/src/Items.cpp`,
  `tests/ItemTests.cpp`). Depends on: none. Save change: no.
- Open: `sim/include/mechapunk/sim/Ids.hpp`, `sim/include/mechapunk/sim/GameTime.hpp`,
  `sim/include/mechapunk/sim/City.hpp` (`RoomKind` only).
- Do:
  0. Add the files to `sim/CMakeLists.txt` and `sim_tests`, the module
     `items` to `scripts/context_budget.py`, and regenerate `docs/MODULES.md`.
  1. Enums `ItemKind` (the table's order), `Material`, `Quality`, `ItemPlace`.
  2. `struct Item { EntityId id; ItemKind kind{}; Material material{}; Quality quality{Quality::Plain}; std::uint32_t count{1}; std::int32_t condition{1000}; std::int32_t charge{}; EntityId owner; ItemPlace place{}; EntityId where; EntityId maker; Tick madeAt{}; bool operator==(const Item&) const = default; };`
     (`charge`: a battery's stored charge, 0 to `Needs::kMax` from `Venues.hpp`; an open bottle's
     drinks left; `maker` and `madeAt` stay empty until task Q).
  3. `struct ItemRules { std::string_view name; bool stacks; std::array<Material, 3> materials; std::uint8_t materialCount; std::uint32_t basePrice; std::int32_t wearPerUse; };`,
     `const ItemRules& RulesOf(ItemKind)` with the table above,
     `std::int32_t WearOf(const Item&)` (the kind's wear times the material's
     and the quality's multipliers, at least 1 where the kind wears),
     `std::int64_t PriceOf(const Item&)` (base times quality),
     `std::string ItemName(const Item&)` (`"+fine glass cup+"` style, a stack
     prefixed with its count: `"12 ceramic plates"`) and the names of the
     enums for the save.
  4. `class ItemIndex` (a cache, never saved): `Build(const std::vector<Item>&)`,
     `const std::vector<EntityId>& In(EntityId where)` (items in a room, in a
     robot's hands or inside an item, by id), `const Item* Find(EntityId)`
     (binary search, items are sorted by id), `First(where, kind)`.
- Tests: names for each quality; a glass cup wears 10 and a steel one 2 (the
  table's numbers); `ItemIndex` finds a room's items in id order.
- Check: build, ctest, `ContextBudget` (module `items`: `Items.hpp`, `Items.cpp`,
  `ItemTests.cpp`, `Ids.hpp`).

### - [x] P2a. The `items` settings group (settings)

- Done 2026-12-06 (save version 65, game 0.65.0). `ItemSettings` in
  `Settings.hpp` with its nine numbers and their entries in `Settings.cpp`;
  `kCurrentSaveVersion`, `kOldestSupportedSaveVersion` and `kGameVersion`
  raised with them and no migration written; the v64 fixture deleted and a
  `v65-city.json` made in its place, the fixture test and the fixtures README
  up to date. Nothing reads the group yet: the seed 7 log is byte-identical
  (only its timing line moves) and all 366 tests pass, including the settings
  sweep at the limits of the new group.
  **Split from P2 on the way:** `StockCity(WorldState&, seed)` writes
  `WorldState::items`, which this plan had reserved for P2b, so the stocking
  rule cannot land before the field does. P2b now takes the field and
  `StockCity` with its tests, P2c the calls.

- Module: settings. Depends on: P1. Save change: yes (the `items` group is
  saved with the city).
- Open: one settings group as the pattern (`rg -n "struct MetroSettings" -A 14
  sim/include/mechapunk/sim/Settings.hpp`) and its entries
  (`rg -n "MECHAPUNK_SETTING\(metro" sim/src/Settings.cpp`),
  `sim/include/mechapunk/sim/Save.hpp`, the fixture test
  (`rg -n "CurrentVersionFixture" -A 80 tests/SaveFixtureTests.cpp`),
  `tests/fixtures/saves/README.md`.
- Do: the guide's "adding a setting" recipe for the nine stocking targets of
  the design section: `cupsPerSeat` 1, `bottlesPerSeat` 2, `platesPerSeat` 1,
  `mealsPerSeat` 3, `shopGoods` 20, `homePlates` 2, `homeCups` 2,
  `drinksPerBottle` 5 and `fineEvery` 10 (each 0 to 100; `drinksPerBottle`
  and `fineEvery` at least 1, so nothing divides by zero or draws from an
  empty range; no min/max pair among them).
- Check: build, ctest, the seed 7 log byte-identical.

### - [x] P2b. The city's items are saved and StockCity fills them (saves, items)

- Done 2026-12-06 (save version 66, game 0.66.0). `WorldState::items` (sorted
  by id) with the four item enums named in `Save.cpp`; `StockCity` in
  `Items.cpp` (declared in `Items.hpp` over a `WorldState` forward declaration)
  stocks apartments, bars, diners, shops, clinics, black markets and the
  workspaces, site offices, clinics and police stations that keep tools, with
  qualities drawn from `Pcg32::FromSeed(seed, kItemStream)` (11). The v65
  fixture was deleted and `v66-city.json` made in its place. Two notes on the
  plan: the design section's "plain quality, every `fineEvery`-th fine" lost
  to this step's drawn ladder (5% junk, 80% plain, 10% fine, 4% superior, 1%
  exceptional; black market batteries are junk), so `fineEvery` waits for the
  nightly restock (P8); and the tools of a site office, clinic and police
  station are one per seat (their `capacity`), the way a workspace's are. The
  seed 7 log is byte-identical and the save differs by the new `items` key
  only; all 367 tests pass.

- Module: saves, with the rule in items. Depends on: P2a. **Save change:
  yes** (`WorldState::items`; the next free version).
- Open: `sim/include/mechapunk/sim/World.hpp` (`struct WorldState`),
  `sim/src/Save.cpp` (the `glz::meta` blocks at the top),
  `sim/include/mechapunk/sim/Save.hpp`, `sim/include/mechapunk/sim/Items.hpp`,
  `sim/src/Items.cpp`, `sim/include/mechapunk/sim/City.hpp` (`Room`,
  `Building`, `Sleeps`), `sim/src/CityInternal.hpp` (`kWorkplaceTypes`),
  the fixture test (`rg -n "CurrentVersionFixture" -A 80
  tests/SaveFixtureTests.cpp`), `tests/fixtures/saves/README.md`.
- Do:
  1. `std::vector<Item> items;` in `WorldState`, sorted by id; ids from
     `state_.ids` like every entity. Enum names in `Save.cpp`.
  2. `void StockCity(WorldState&, std::uint64_t seed)` in `Items.cpp`,
     called by nothing yet: per apartment `homePlates` and `homeCups` per
     sleeper, owned by the apartment's owner, as two stacks; per venue its
     equipment and stock by the table's "used by" column and the settings,
     scaled by its capacity, owned by the venue's owner (Bar: cups and
     bottles; Diner: plates and meals; Shop: snacks, coolant, batteries,
     plates and cups, `shopGoods` of each; ChargingBay, RepairShop, Arcade:
     none; Clinic: scanners as tools, below); per workspace and staff room
     one tool of its kind per place of a shift. There is one
     `RoomKind::Workspace` for every industry: the industry is the room's
     name, which starts with its type's `workspace` in `kWorkplaceTypes`:
     "Smelting Bay" (foundry): welder; "Assembly Cell" and "Service Bay":
     wrench; the data farm's workspace: scanner; the corp tower's and the
     noodle bar kitchen's: none. `SiteOffice`: wrench; `Clinic`: scanner;
     `PoliceStation`: baton; `CrewRoom`: none. The black market: knives (3),
     pipes (5) and junk batteries (3). Qualities from
     `Pcg32::FromSeed(seed, kItemStream)` with
     `constexpr std::uint64_t kItemStream = 11;` in `Items.cpp` (11 is free;
     do not copy another stream number, 7 is used twice already)
     (5% junk, 80% plain, 10% fine, 4% superior, 1% exceptional).
  3. Bump the versions, new fixture; its test checks the `items` key
     round-trips (an empty city until P2c calls `StockCity`).
- Tests: a generated city of 2000 robots stocked by calling `StockCity`
  directly in the test: every venue has stock, every apartment its plates;
  the count of items is under 6 per robot; a save round trip keeps them.
- Check: build, ctest; the seed 7 log byte-identical (nothing calls
  `StockCity` yet; the save differs by the new key).

### - [x] P2c. StockCity is called and the save size is checked (generation, life-cycle)

- Done 2026-12-07 (save version 67, game 0.67.0). `World::Generate` ends with
  `StockCity`, so every new city starts stocked, and a newcomer's apartment
  gets its kit in `AddNewcomer`: plain plates and cups by the `items`
  settings, owned by the room's owner, no draw. The v66 fixture was deleted
  and `v67-city.json` made in its place; its test checks the city has items
  in homes, venues and workspaces and that they survive the round trip. One
  deviation from P2b's "ids from `state_.ids` like every entity": the items
  got their own saved counter, `WorldState::itemIds` at `kItemIdsBase`
  (2^48), because the shared counter shifted every id allocated after a
  stocking - and building styles, floor plates and hands are read off ids,
  so the seed 7 story moved from day 2 and two calibrated tests (the
  officers' patrol rule and the construction floor) failed; with the own
  counter the seed 7 log is byte-identical again (the save differs by the
  version keys, the new `itemIds` key and the stocked `items`, the entity
  counter is untouched) and all 367 tests pass. The save at 10000 robots
  grows from 26,154,330 to 41,310,874 bytes (+58.0%) with 41,534 items,
  about 4.2 per robot, within the design's under-6 target.

- Module: generation, with one call in life-cycle. Depends on: P2b. Save
  change: no.
- Open: where `World::Generate` ends (`rg -n "World::Generate" -A 90
  sim/src/Generation.cpp`), `AddNewcomer` (`rg -n "void World::AddNewcomer"
  -A 115 sim/src/LifeCycle.cpp`), the fixture test.
- Do:
  1. `StockCity` at the end of `World::Generate`; a newcomer's apartment gets
     its kit in `AddNewcomer` without a draw (plain).
  2. The fixture test checks the city has items in homes, venues and
     workspaces.
- Tests: the fixture test above; a save round trip keeps the items.
- Check: build, ctest; the seed 7 log byte-identical (nothing uses items),
  and write in the note the save size at 10000 robots before and after
  (`mechapunk-sim --seed 1 --robots 10000 --minutes 60 --save X`): it must
  not grow by more than 20%. If it does, stop and report it: the stacks rule
  needs another look before the task goes on.
- Decision 2026-12-06 (user): the 20% cap above is lifted for this step -
  stocking the city grows the save by about 56% at 10000 robots (the done
  note has the exact before and after), and save-size work belongs to the
  optional E4 task, not this one.

### - [ ] P3. Items are checked on load (validation)

- Module: validation. Depends on: P2. Save change: no.
- Open: `sim/src/Validation.cpp`, `sim/include/mechapunk/sim/Items.hpp`,
  `tests/ValidationTests.cpp`.
- Do: ids unique and sorted; an owner that is a robot or an organization;
  a place that exists (a room, a robot, an item that is a bag or parcel, and
  never itself or inside its own contents); `count >= 1` and `count == 1` for
  kinds that do not stack; condition 0 to 1000; a material the kind can be
  made of; `charge` within its range. Leave the held-item rule to P4.
- Tests: one broken rule each refused with a message naming the item.
- Check: build, ctest.

### - [ ] P4. What a robot holds is items (bodies, arrivals, careers)

Too big for one commit: **P4a** (bodies, saves, validation: `held` becomes
ids, `PickUp`/`PutDown`, items 1, 4 and 5 below, the save change),
**P4b** (arrivals and careers: tools on shift, item 2), **P4c** (arrivals:
bags and parcels, item 3). Each ends in a commit that builds and passes.

- Module: bodies, with the call sites in arrivals and careers. Depends on:
  P0, P3. **Changes results** a little (a bag holds what the shop sold, see
  3). **Save change: yes** (`Robot::held` holds item ids).
- Open: `sim/include/mechapunk/sim/Body.hpp`, `sim/src/Body.cpp` (`PickUp`,
  `PutDown`, `FreeHands`), `sim/src/Arrivals.cpp` (the pick-ups), `sim/src/Careers.cpp`
  (`EndShift`), `app/SimulationHost.cpp` (where `held` is copied into the frame),
  `sim/src/Save.cpp` (the `HeldItem` names, about line 87),
  `rg -n "HeldItem" sim app tests` for the rest. Today a tool is picked up
  only at a `SiteOffice` (wrench as `Tool`) and a `PoliceStation` (baton),
  in `Arrive`.
- Do:
  1. `Robot::held` becomes `std::vector<EntityId>`. `PickUp(Robot&, Item&, settings)`
     moves an item into a free hand (`place = Held`, `where = robot.id`);
     `PutDown(Robot&, Item&, EntityId room)` puts it in a room. `HeldItem` stays
     as the kind of thing a hand shows, and `HeldKindOf(const Item&)` maps an
     item to it (bag: Shopping, parcel: Parcel, baton: Baton, any tool: Tool;
     anything else: Tool for now, P10 draws each kind).
  2. Clocking in takes the first free tool of the job's kind in the
     workspace (the police station's baton for an officer, as today); the
     end of the shift puts it back there. No tool free: nothing in hand (P6
     makes that matter).
  3. Leaving a shop: a Bag item (owned by the robot) is created in its hand
     with one item of the shop's stock inside, owned by the robot - the
     first of batteries (only if the robot owns none), coolant, snacks,
     plates (only if its home has fewer than `homePlates`), cups, in that
     order, while the shop has it. Leaving the black market: a Parcel with a
     weapon inside for a gang member who has none, else a junk battery, else
     empty. Arriving home: the bag's or parcel's contents go into the
     apartment (stacks merge), the bag or parcel is deleted.
  4. Validation (in `Validation.cpp`, one rule): `held` lists exactly the
     items whose place is `Held` by this robot, at most `FreeHands` allows.
  5. `RobotFrame::held` stays a `std::vector<sim::HeldItem>`, filled by
     `HeldKindOf` in `Publish`, so the view needs no change yet.
- Tests: an officer holds the station's baton on shift and the station has
  it back after; a shopper arrives home and its apartment has the bought
  item; `L`'s tests of holding pass.
- Check: build, ctest, new fixture, the quick run before and after in the
  note.

### - [ ] P5. Venues use their stock and run out (new module `item-uses`)

- Module: item-uses (new: `sim/src/ItemUses.cpp`, `tests/ItemUseTests.cpp`), with
  one call from arrivals, one from `UpdateNeeds` and one in the midnight order.
  Depends on: P4. **Changes results.** Save change: yes (settings
  `items.outOfStockPercent` 50 and `items.outOfStockPenalty` 200, the field
  `Robot::unserved`, and the counters `DayCounters::mealsServed`, `drinksServed`,
  `itemsBroken`, `outOfStock`).
- Open: `sim/src/Arrivals.cpp` (the venue part of `Arrive`: `rg -n
  "RobotActivity::Visiting;" sim/src`), `sim/src/World.cpp`
  (`UpdateNeeds`, `Step`'s midnight order), `sim/src/Outings.cpp` (where a venue
  is scored), `sim/include/mechapunk/sim/Items.hpp`,
  `sim/include/mechapunk/sim/Economy.hpp` (`DayCounters`, `Books`).
- Do:
  1. `bool World::ServeGuest(Robot&, EntityId venue)` in `ItemUses.cpp`,
     called on arriving at a venue as a guest: a bar pours a drink (the open
     bottle's `charge` falls by one; at 0 the stack's count falls and the
     next is opened at `drinksPerBottle`) into a cup, a diner or noodle bar
     serves a meal (the stack's count falls) on a plate; the cup or plate
     wears by `WearOf` and may break (see the design's stacks). False when
     the venue lacks what it serves.
  2. A guest not served gets `outOfStockPercent` of the venue's effects in
     `UpdateNeeds`. Whether it was served is saved: `bool unserved{false};` in
     `Robot`, set on arrival and cleared when the visit ends, so a world saved
     and loaded mid-visit runs on exactly as one that was not (a cache rebuilt
     on load would forget it, and the two would part ways). `Decide` takes
     `outOfStockPenalty` off a venue out of what it serves.
  3. `World::Restock()`, in the midnight order just after `SettleEconomy`,
     as the design's "restock is paid for already" says.
  4. Count meals and drinks served, items broken, and guests not served.
- Tests: a bar with no bottles leaves its guests unserved and gets fewer
  guests the next day; a restock after a paid night fills it again; an
  owner who paid half its supplies gets half; the money adds up exactly as
  before (`ValidateEconomy` and the totals equal a run with items switched
  off by setting every stock to 0).
- Check: build, ctest, new fixture, the quick run before and after in the
  note.

### - [ ] P6. Work needs its tool, tools wear and break (careers)

- Module: careers (24.6k of 25k: put the rule in `ItemUses.cpp` as
  `World::UseTool(robot)` and add only its call to `Careers.cpp`). Depends
  on: P5. **Changes results.** **Save change: yes**
  (setting `items.missingToolPenalty` 4, 0 to 100).
- Open: `sim/src/Careers.cpp` (only `EndShift` and the performance scoring
  near it, about lines 137 to 168),
  `sim/src/ItemUses.cpp`, `sim/include/mechapunk/sim/Items.hpp`.
- Do: a shift ended without the job's tool in hand loses
  `missingToolPenalty` performance; a tool used for a shift wears by `WearOf`
  and is deleted at 0 (counted as broken); the nightly restock replaces it
  (P5's rule: tools are part of a workspace's target).
- Tests: a robot whose workspace has no wrench does worse than one with a
  wrench; a wrench used for enough shifts breaks and is replaced after a
  paid night.
- Check: build, ctest, new fixture.

### - [ ] P7. Batteries (item-uses)

- Module: item-uses. Depends on: P5. **Changes results.** **Save change:
  yes** (settings `items.takeBatteryBelow` 500, `items.swapBatteryBelow` 200,
  `items.batteryChargePer10Minutes` 40, each 0 to 1000; counter
  `DayCounters::batterySwaps`).
- Open: `sim/src/ItemUses.cpp`, `sim/src/World.cpp` (`UpdateNeeds`),
  `World::StartWalk` in `sim/src/Walks.cpp` (the leaving-home hook above),
  `sim/include/mechapunk/sim/Items.hpp`.
- Do: a robot leaving home with its charge below `takeBatteryBelow` takes its
  most charged battery from home in a free hand; away from home, when its
  charge falls below `swapBatteryBelow`, it swaps: its charge rises by the
  battery's `charge` (up to `Needs::kMax`), the battery's falls to what did not
  fit, and the battery wears by `WearOf`; home again it puts the battery down,
  and a battery at home charges by `batteryChargePer10Minutes` times
  `kPeriodScale` at each needs update while the robot rests there
  (`activity == Resting` and `location == apartment`). New batteries come charged.
- Tests: a robot with a charged battery out late does not fall below the
  swap line; the battery is home and charging the next morning.
- Check: build, ctest, new fixture.

### - [ ] P8. Weapons in robberies and fights (gangs)

- Module: gangs. Depends on: P4, P6 (the baton restock). **Changes results.** **Save change: yes**
  (settings `crime.knifePercent` 150, `crime.pipePercent` 130,
  `crime.pistolPercent` 200, each 100 to 1000; counter
  `DayCounters::armedRobberies`).
- Open: `sim/src/Gangs.cpp` (`ConsiderCrime`: the fight from about line 534,
  the robbery's hurt at about 656, the robber's free hand at about 613,
  `officerInRoom` at about 630; `PatrolArrests` at about 499), `sim/include/mechapunk/sim/Items.hpp`, the settings files.
- Do: a gang member picks up the weapon it owns when it leaves home (it goes
  back down at home, like a battery; the hook above); a robber holding a
  weapon hurts by `robberyDamage` times the weapon's percent, and a fighter's
  blow does `crime.fightPartDamage` and `fightWear` times its weapon's
  percent; the weapon takes one hand, so a robber needs its other hand free
  for the loot (today's free-hand check);
  the weapon wears by `WearOf` each time; a robbery also takes one item from
  the victim's hands (a bag first) into a free hand of the robber, who owns
  it from then on. Arrests have no roll today: an officer on shift in the room
  turns an attempt into an arrest (`ConsiderCrime`, B5, and `PatrolArrests`,
  B13). The new rule: an officer whose hands hold no baton (its station ran
  out, P6) cannot arrest a robber holding a weapon, and that robbery goes
  through. No weapon: today's numbers exactly.
- Tests: an armed robbery hurts more than an unarmed one; a robbed shopper's
  bag ends up in the robber's hand; an officer with no baton does not stop an
  armed robber but does stop an unarmed one; a gang without weapons robs as
  today.
- Check: build, ctest, new fixture, and the one long run of this task: seed 1,
  10000 robots, 40 days, `--quiet`, in the background (or 4000 robots for
  20 days). Write robberies, armed robberies, arrests, fights, items broken
  and guests not served, and the same numbers from before P5, in the note.

### - [ ] P9. Round shapes and item props (rendering)

- Module: rendering. Depends on: none. Save change: no.
- Open: `app/Props.hpp`, `app/Props.cpp` (the `Mug` prop as the pattern: `rg -n "PropKind::Mug" -A 12 app/Props.cpp`), `app/GameRenderer.hpp`
  and `app/GameRenderer.cpp` (where `assets_.cube` is loaded, ~line 214),
  `app/CityStatic.cpp` (`AddStaticModel`: how a part becomes a mesh item).
- Do:
  1. `enum class PropShape : std::uint8_t { Box, Cylinder };` and `PropPart::shape`
     (default `Box`). A unit cylinder model `assets/models/cylinder.obj`
     (16 sides, radius 0.5, height 1, base on y = 0 like the cube, with
     normals), copied by the root `CMakeLists.txt`'s asset loop
     (`assets/models` is a new folder; the loop near `CMakeLists.txt` line 126
     already copies it when it exists, so no CMake change), loaded into
     `assets_.cylinder`; every place that turns a `PropPart` into a draw picks
     the mesh by `shape`: `CityInteriors.cpp` (`ForEachPart`/`SubmitModel`,
     view-interiors), `CityStatic.cpp` (`AddStaticModel`, view-core) and
     `BuildingLab.cpp` (building-lab). One commit per module: rendering
     first, then each caller. The model-file override (item 3) is its own
     commit after them.
  2. New `PropKind`s, each 1 to 6 parts, sized to real objects: `Plate` (a
     flat cylinder 0.24 m), `PlateStack` (five), `Cup`, `Bottle` (cylinder body
     and neck), `Battery` (a box with a glowing charge strip), `Wrench`, `Welder`
     (body, nozzle, a glowing tip), `Scanner` (a handle and a glowing
     screen), `Baton`, `Knife`, `Pipe`, `Pistol`, `Bag` (today's shopping bag,
     made a prop), `ParcelBox`.
  3. **Model files override props**: at start, for each `PropKind`, if
     `models/props/<name>.obj` exists next to the exe (`<name>` the kind in
     snake case, from a `PropName(PropKind)` table), the renderer draws that
     mesh, tinted by the prop's first part's colour, instead of the boxes.
     Write the convention into `assets/models/props/README.md`: metres, base
     on y = 0, front +z, one material. The files are made with Forma (guide
     section 2: its axes differ from the game's).
- Tests: `tests/FigureTests.cpp` style: every new kind has at least one part
  and fits a 1 m box; `PropName` is unique.
- Check: build, ctest. Not seen in the game.

### - [ ] P10. The figure holds each kind of item (ui, then view-core)

- Module: ui (`RobotFrame`), then view-core and rendering (`RobotFigure`) as a
  second commit. Depends on: P4, P9. Save change: no.
- Open: `app/SimulationHost.hpp` and `app/SimulationHost.cpp`; then
  `app/Props.hpp` (`FigureBody`), `app/Props.cpp` (`RobotFigure`),
  `app/CityViewInternal.hpp` (`FigureBodyOf`).
- Do: `RobotFrame` gains `std::vector<sim::ItemKind> heldKinds` (hand order;
  the `RobotFigure(..., Carried)` overload and the `Carried` enum go with
  the four flags);
  `FigureBody`'s four flags become `std::array<std::optional<PropKind>, 2> inHand`
  (left, right), filled by `FigureBodyOf` from the kinds (dominant hand
  first, as `BodyLists` does); `RobotFigure` draws that prop in that hand,
  turned the way the arm points.
- Tests: `FigureTests` count the parts of a figure holding a knife and a bag.
- Check: build, ctest. Not seen in the game.

### - [ ] P11. Rooms show their items (ui, then view-interiors)

- Module: ui (an items list in the frame), then view-interiors. Depends on:
  P5, P9. Save change: no.
- Open: `app/SimulationHost.hpp` and `.cpp` (where the economy frame is filled
  every ten minutes); then `app/CityInteriors.cpp` (`SubmitInterior`, props and
  spot items), `app/Interior.hpp` (`Spot::item`). The shelves and counters
  themselves are placed by the floor plans (`InteriorStores.cpp`,
  `InteriorHomes.cpp`, floor-plans module): a third commit if their places
  must change.
- Do: the frame carries the open building's items only (by room, refreshed
  every ten minutes with the economy frame; never the whole city's). A
  venue's goods shelves and bottle shelves show as many bottles, plates or
  goods as its stock holds, up to what the shelf has room for; a guest's
  spot item is the cup or plate it was served in (a drink only if it was
  served); a home's kitchen counter shows a stack of its plates and its
  cups, and a battery on the counter while one charges there; a workspace's
  tools lie on its benches while nobody holds them.
- Tests: `layout_tests`: the number of drawn bottles follows a frame's stock.
- Check: build, ctest. Not seen in the game.

### - [ ] P12. Every item a page (new module `item-lists`, then inspector)

- Module: item-lists (new: `app/ItemLists.hpp`, `app/ItemLists.cpp`,
  `tests/ItemListsTests.cpp` in `mechapunk_layout`), then inspector, then
  robot-pages. Depends on: P11. Save change: no.
- Open (one commit's files at a time): `app/OrganizationLists.hpp`,
  `app/OrganizationLists.cpp` and `tests/OrganizationListsTests.cpp` (the
  pattern) for **P12a**; then `app/Inspector.cpp` (`DrawRoom`), `app/Links.hpp`,
  `app/Links.cpp`, `app/InspectorInternal.hpp`, `app/CityView.hpp`
  (`Selection`) and `app/InspectorOrganization.cpp` for **P12b**; then
  `app/InspectorRobot.cpp` for **P12c**.
- Do (guide section 9): `Selection::item`; an item page (its name as Dwarf
  Fortress writes it, kind, material, quality, condition as a bar, charge or
  drinks left, count, value, owner, where it is, what is inside it, and maker
  and date once task Q sets them, every name a link); `ItemLink`; "Items here"
  on the room page, "Holds" and "At home" on the robot page, "Stock" on the
  organization page, each a clipped table. The frame needs the selected
  item's details only: add an `ItemFrame` for the selection rather than every
  item of the city.
- Tests: the rows of a room, a robot and an organization of a generated city,
  never skipping.
- Check: build, ctest. Not seen in the game.

### - [ ] P13. Items in the statistics (statistics)

- Module: statistics. Depends on: P5 to P8. Save change: no (the counters are
  theirs).
- Open: `app/Statistics.cpp` (the Society tab's Bodies section, as the
  pattern), `app/StatisticsInternal.hpp` (`PlotCount`).
- Do: an Items section: meals and drinks served, guests not served, items
  broken, battery swaps, armed robberies, each a row and a plot by day.
- Check: build, ctest.

## Done when

- [ ] P0-P13 are ticked, venues serve from stock and run out, tools and
      weapons matter, batteries are carried, every item can be inspected and
      is drawn where it is, and the guide's table marks P done.
