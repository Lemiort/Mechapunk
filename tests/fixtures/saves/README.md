# Save fixtures

Saves older than `kOldestSupportedSaveVersion` (`Save.hpp`) are not
supported: their migrations, fixtures and tests were removed, and the game
refuses them with "Save version N is not supported". Only the fixture of the
current version is kept.

| File            | Version | How it was made                                                           |
| --------------- | ------- | ------------------------------------------------------------------------- |
| `v105-city.json` | 105    | `mechapunk-sim --seed 11 --robots 100 --minutes 28440 --save v105-city.json` (game 0.105.0) |

`v105-city.json` stops on the third Saturday (Day 20, 18:00) in a town of 100
robots, with every system of the game running: City Hall collecting taxes,
venues with prices and rents moved, apartment classes, police and metro
staff, gangs, a chronicle that names accounts, every building's architectural style and the lot it stands on (task S, step
S4a: `lotWidth` and `lotDepth` in whole meters, picked by `LotFor` where the
building was made). It raised no construction site, so its
projects are empty. Every tunable number of the simulation is a saved setting
(behaviour, careers, the city's layout, money, population, social life,
venues; since version 30 the seed town's, since 31 the wealth spread, since
32 the dormitory rule, since 33 immigration, since 34 the street growth
settings, since 35 the metro growth settings, since 36 the bank growth
setting, since 37 the corporation growth setting, since 38 the price index in
the daily statistics, since 39 the inflation target settings, since 40 the
gang growth settings, since 41 the growth events of the chronicle, since 72 the workplace desk area, since 74 the demolition settings, since 75 the notice nights, since 76 the payback nights); this
one was made with the defaults. From version 70 a dormitory's style may save as
`"dorm"` (task S, step S5a: a dormitory is a style of its own and
`StyleOf` never picks it; the seed town's dormitory carries it). This fixture
was made without a seed town, so no building saves `"dorm"`. From version 71
every room also saves the `unit` it stands in: the index of its unit in its
floor's `LabFloorPlan::units` (task S, step S5b: the homes and stores of a
generated habitat and the homes a site raises come from the architect's plan,
`RoomsOfPlan` in `sim/src/architect/`, so a home's class, its rent and its
unit follow the plan's unit, and the shopfront's empty units save as
`"vacantStore"` rooms). From version 72 a workplace's rooms come from the
plan too (task S, step S5c): each floor zone of the plan whose enclosure is
open - office, workshop, production, market, racks, ward - saves as a
`Workspace` room holding its area over `city.deskAreaSquareMeters` square
meters per desk, clamped 2 to 40; a workplace stands the least height whose
plan holds the jobs generation asked; the generation and construction names
stay "{type.workspace} {n}" and "Work Floor {n}"; the sim's `BuildingForm`
plates are gone and the view's copy lives in `app/Plates.*` until S6c.
From version 76 the construction settings gained `paybackNights` (30-720,
default 120) (task S7, step S7c: the owner's rule for redevelopment) - the
nights of extra rent the rule wants a habitat to bring before it redevelops -
and the chronicle gained the `redevelopment` event the rule's new site emits
(events are not part of the saved state). This fixture's town was never short
of homes in the run, so the rule never fired and its projects are empty;
`ARedevelopmentTearsDownAnOldHabitatAndRaisesANewOneOnItsPlot` in
`tests/ConstructionRedevelopmentTests.cpp` runs it.
From version 75 a project also saves the nights `noticeLeft` its
redevelopment notice has left (task S7, step S7b: moving out), and the
construction settings gained `noticeNights` (0-30, default 3): the nights
a demolition gets to move its building out - closing its venues, moving
its residents the way an eviction moves them and clearing a gang's turf -
before its floors come down once the notice has run and the building
holds nobody. This fixture raised no site, and its town was never short of
homes, so nothing redevelops and its projects are empty;
`ARedevelopmentMovesAHomeOut BeforeItComesDown` in
`tests/ConstructionMoveOutTests.cpp` runs one.
From version 74 a project saves its kind - `"build"` or `"demolish"` - and
`ProjectReason` gained `"redevelopment"` (task S7, step S7a: demolition is
a project), and the construction settings gained `demolishFloorsPerNight`
and `demolitionCostNight`, the floors a demolition takes down each night
and its price. No demolition project exists yet, so this fixture's
projects are empty; `DemolitionTakesAFloorsDownEachNight` in
`tests/ConstructionTests.cpp` runs one.
From version 73 a habitat's construction-raised floors also save the demand
their plans were cut with (task S6, step S6a): each floor `raiseFloor`
raised appends its floor number and the four market class shares
`World::HomeDemand()` asked that night - the very array `HabitatPlanParams`
read - to the building's `floorDemand`, sorted by floor, so the view can
re-plan a raised floor with the demand it was cut from instead of a tonight's
read that would cut different units. A generated building's list is empty
and a workplace's stays empty, its plan reads no demand; a dormitory records
like any habitat even though its plan ignores the demand. This fixture raised
no construction site, so no building carries the list; the round trip is what
proves the key reads and writes, and `RaisedFloorsRecordTheDemandTheirPlan
Read` in `tests/ConstructionTests.cpp` recounts a raise's demands.
From version 69 every building also saves the lot
it stands on, `lotWidth` and `lotDepth` in whole meters (task S, step S4a):
`LotFor` picks it where the city is generated and where a site rises - the
style's rules' least plus a share of the corner's room up to 32 m - and the
view stands the block on it, parks keeping the old size. From version 47 every robot also carries the list of items it holds (empty when
nothing is in its hands). From version 42 every robot also carries its
five body parts: head, torso, left hand, right hand and legs, each with a
condition from 0 to 1000 and a flag saying the part is lost, plus the hand
the robot works with. The head and the torso carry what the robot's wear
allows today - `kMaxWear - wear`, never below 0 - rather than a value fixed
at birth, because step L3a caps and mends them wherever wear moves: this
town's oldest robots sit well below whole and its most worn robot sits at
0 and is scrapped at the next midnight. From version 52 the city also
saves its metro as laid track: the guideway's nodes, its Bézier segments with
the length each was laid at, its crossings and its platforms, and one line
per row and column of stations as a saved cycle of moves with its stops, so
a load never re-derives the metro from the stations (task N, step N2b); this
town's track is still the grid its stations alone imply, and step N7c is
what lays track that turns a corner. From version 59 a robot that was walking
when the save was written carries the steps of its trip (task O, step O3a):
each names its kind - indoors, stairs, street, the station's stairs, a wait,
a ride, a change of line - the minutes it starts and ends, and the room, node
or platform it passes or the line, run and stops it rides; the last step ends
at the minute `nextActionAt` names, and a robot at rest, at work or in a venue
carries no steps. From version 60 a robot saves no copy of a ride of its walk
of the metro any more: the five fields `rideFrom`, `rideVia`, `rideTo`,
`boardsAt` and `alightsAt` went, and the ride steps of those same saved steps
say which line, which run of that line's service day and which two stops it
rides, with the first `Wait` step of the route naming the minute it stepped
onto its boarding platform (task O, step O3d), so this fixture's JSON has no
`rideFrom` key in it. From version 66 the city also saves its items (task P, step P2b): the plates, cups, tools and weapons of the city as objects with a kind, material, quality, count, condition, owner and place, sorted by id; `StockCity` in `Items.cpp` stocks the list when a city is generated (step P2c) - plates and cups in every home, the equipment and stock of every venue and a tool per shift seat of every workplace - and a newcomer's home gets a plain plate and cup kit when they move in, so this town's `items` is full and the round trip proves the enums' names read and write at last. From version 67 the items' ids come from a counter of their own, `itemIds`, raised to 2^48 (`kItemIdsBase` in `World.hpp`) so that stocking a city never shifts an entity's id - building styles, floor plates and hands are read off entity ids - and an item id can never meet an entity's; this town's 599 items hold ids from 2^48 up. From version 65 the settings have an `items` group (task P, step P2a): the stock targets of the item task - cups, bottles and plates per seat of a venue, meals per seat, the goods a shop stocks, plates and cups per sleeper of a home, how many drinks one opened bottle pours and how often an item is stocked fine; nothing reads them yet, so this town runs exactly as a version 64 town ran. From version 64 a building's style names the shape of its floors (`slab`, `setback`, `terraced`, `gallery`, `pointTower`, `skyscraper`, `twinTowers`, `shed`; task R, step R1; from version 68 without `stacked` and `staggered`, task S, step S0), and the homes and workspaces on each floor are as many as that shape holds. From version 63 every metro line also saves how many trains run it (0: as many as the headway rule gives), the robots full trains left on its platforms today and yesterday, and the settings `crowdedPerTrain` and `trainCost` (task O, step O10). From version 62 the settings also have the metro's `seatsPerCar`, `standingPerCar` and `maxRunsWaited` and the day's counters `leftOnPlatform` (task O, step O8): a ride step names the car and the place it holds and the doors it uses, and a robot that found a train full waited for the next run. From version 61 the settings have a `nav` group (task O, step O5): the elevators' sweep, the stairs' pace and the seconds a robot spends indoors between a room and its core; a route may hold `elevator` steps naming a building, a car and a place, and its indoor steps take those seconds. Three robots are walking at this minute, so the fixture
has routes to read and write - a hundred-robot town walks more than it rides,
and none of them is on a train at the minute it was written - and the
guideway those steps would name a ride at is the saved one above.
`CurrentVersionFixtureLoadsAndRoundTrips`
loads it, checks that saving it again reproduces it byte for byte, and
runs a day.

From version 85 the city saves its civic centre (REQ-302): `centre` names the
nodes at the corners of the square, the crossing where the metro lines meet
and the strip kept free for the intercity track; `square`, `cityHall` and
`station` are not set until those stand. The grid starts at 5 x 5, so every
town changed: this one raises no site in its twenty days and holds no tools at
its workplaces, so `Save.ATownThatBuildsRoundTrips` saves and reads back a town
of 300 robots that has both.

## Changing the save format

Any change to `WorldState` or the types inside it (field names, enum names,
nesting, meaning of a value) changes the format:

1. Increase `kCurrentSaveVersion` and `kGameVersion` in
   `sim/include/mechapunk/sim/Save.hpp`.
2. Raise `kOldestSupportedSaveVersion` to the new version: a save of an older
   version is refused, so no migration is written and `kMigrations` in
   `sim/src/Save.cpp` stays empty. A migration is kept only for a version this
   game still reads, and it edits the untyped JSON of the `world` object, so
   it never depends on today's C++ types; reading uses
   `error_on_missing_keys`, so every new key would have to be added to the
   old save's JSON.
3. Write a new fixture for the new version with `mechapunk-sim` and add it to
   the table above; point `CurrentVersionFixtureLoadsAndRoundTrips` at it.
   Delete the fixture of a version that is no longer supported.

From version 77 a workplace may stand in a venue style (task S8b): a mall, a
mini-market, a precinct, a hospital, a warehouse or a factory saves its
`style` as `"mall"`, `"miniMarket"`, `"policeStation"`, `"hospital"`, `"warehouse"`
or `"factory"`, at the floors and lot the lab's rules give that style (a lot
may be bigger than the corner's 32 m: the style's least). `StyleOf` never
picks them; the workplace's type does.

From version 78 a city may hold venue buildings (task S8c): a building of kind
`"venue"` stands in the style `"cinema"` or `"theater"` and holds rooms of
kind `"cinema"` (a screen) or `"theater"` (an auditorium), each in the plan
unit it stands in. They are venues like a bar: robots visit them and work
shifts in them. A city of 100 robots has one of each.

From version 79 every building also records where it stands on the land
(task X, step X4): its `frontage` names the street edge the lot stands on -
the edge's `from` and `to` node ids in the order `City::edges` stores them -
with `side`, +1 the right of the direction from `from` to `to` and -1 the
left, and `offset`, metres along the edge from `from`'s centre to the lot's
first metre. The building's entrance stays at the nearer end of its
frontage. An unset frontage has `from == to`; this fixture's town stands
every building, depots included, on a street, so every building of it
carries a set frontage. `CityBuildings.EveryBuildingHasAFrontage` in
`tests/CityTests.cpp` counts the set ones and the overlaps they leave, and
`FrontageSurvivesTheRoundTrip` in `tests/SaveTests.cpp` reads them back.

From version 80 the free corner plots are gone (task X, step X7c3): the
city saves no `lots`, every building must have a frontage, and free land is
whatever the streets and the lots leave. The blocks run 90 to 230 m. Seed 8
is the first seed whose town passes `Save.CurrentVersionFixtureLoadsAndRoundTrips`
(seeds 8, 9 and 10 do; measured on 2026-12-13). The numbers quoted above for
older versions are not re-measured for this town.

From version 81 every building keeps a 1 m gap round it (`kLotMarginMeters`
in `Land.hpp`): a frontage's `offset` names where the building's plot starts,
its footprint stands 1 m in from the plot and from the street line, and no
two plots overlap, so neighbours stand 2 m apart. A version 80 frontage would
put its building a metre off, so the version is new. Seed 11 is the first
seed from 8 up whose town passes the fixture test: the towns of seeds 8 to 10
hold no workspace with items in it (measured on 2026-12-13).

From version 82 the city settings have `builtFrontagePercent` (5-95,
default 60; task X, step X8c2): the most of the street frontage a generated
city's lots may take. Generation starts at a 4 x 4 grid and grows it until
the buildings fit (X8c3), and lots follow each style's own rules with no
32 m cap (X8d), so this town is compact: unlike the version 81 town it raised
a construction site in its twenty days - the fixture carries a project, its
site office and the floor demands of raised floors - and it scrapped nobody,
so its `departed` is empty (`LifeCycle.TheCityRenewsItself` saves and reads
back a city that scrapped robots).

From version 83 every organization keeps its business's records (task Y,
step 1): `founder`, the robot that founded it (none for the chains the city
starts with), `foundedAt` and `closedAt` (0 while open), and `profitAverage`
and `lossNights`, its running nightly profit and the streak of losing nights
behind it. SettleEconomy updates the two from each open business's books each
midnight, taxes booked and all; nothing reads them yet, and the fixture's
town had settled nineteen midnights before it stopped.

From version 84 every robot wears its body parts and a suit (REQ-279): items
of kind `bodyPart` (steel) and `garment` (fabric), place `worn` with the
robot as `where` and owner, and every item saves its `design` by name, empty
for other kinds. A load checks that each robot wears one outfit of the
wardrobe.

From version 86 City Hall stands in the city (REQ-304): the first building, of kind `civic`
and style `cityHall`, named by the centre's `cityHall`, with rooms of kind
`civicOffice` that City Hall owns. The kinds `stationHall` and `square` and the
styles `centralStation` and `square` are kept for the steps that follow.

From version 87 City Hall has clerks (REQ-305): its `shift` is
set, robots work in its `civicOffice` rooms, and the settings have a group
`civic` (`robotsPerClerk`, `minClerks`, `clerkWage`).

From version 88 City Hall has the rooms of its new shape: eight whole floors under two towers (REQ-304).

From version 89 City Hall has offices up both towers, counters by its entrance and its halls on top, so its rooms are others.

From version 90 the central station stands south of the square (REQ-308): the second building, kind `civic` and style `centralStation`, named by the centre's `station`, with one room of kind `stationHall`. The city holds `intercity`, the line's `track` (a guideway of its own) and `platformMeters`, and the settings a group `intercity` (`trainsPerDay`, `firstArrivalMinute`, `minutesBetween`, `standMinutes`).

From version 91 the newcomers on their way are saved, and a robot that comes off an intercity train walks an `alight` step first (REQ-309).

From version 92 the central square stands in every city with a centre, a building with one
room of its own that robots visit, and `settings.square` has its rules.

From version 93 (REQ-312) the world saves the music on the central square while somebody plays (`performance`: who, from when to when, and the tips so far), and the settings of it.

From version 94 the metro runs below ground at the centre: track nodes there lie below the street, and a rider's station stairs name the square or the station they lead to (REQ-314).

From version 95 the settings of a world have no number of newcomers a night: a growing town takes as many as it has room for (REQ-318).

From version 97 the goods of the city are used up (REQ-322): the world saves `trade`, the books of today and yesterday and the stock of last midnight, each per item kind; a robot saves `unserved` while a visit found nothing to serve; `settings.items` has eleven more numbers. An item of count 0 is one used up since midnight.

From version 98 City Hall has customs (REQ-323): its first counters are a room of kind `customs`; `trade` saves what customs has to sell (`customs`, per item kind), and its books `imported` in place of `restocked`, `importers`, `importCost` and `customsFees`; an organization saves `goodsPaid` and `goodsFund`; the settings have a group `customs` (`feePercent`, `unitsPerTrain`).

From version 99 the city makes goods (REQ-324): `trade` saves a list `batches`, one a maker that has worked (`room`, `kind`, `design`, `units`, `minutesDone`, `madeToday`), and its books `made`, `delivered` and `makerIncome`; an item's `maker` and `madeAt` are filled in; the settings have a group `goods` (`workPercent`, `batchUnits`, `makerStorage`).

From version 100 couriers bring the goods (REQ-325, REQ-326): `trade` saves a list `deliveries` (`id`, `orderedAt`, `kind`, `design`, `quality`, `count`, `from`, `to`, `seller`, `buyer`, `price`, `state`, `courier`, `returned`), `nextDelivery`, `courierFee` and `lateNights`, and its books `exported`, `deliveries`, `deliveriesInTime`, `courierFees` and `exportIncome`; rooms of kind `courierDepot` and organizations of sector `delivery` appear, and a robot may hold a `load`; the settings have a group `delivery` and more numbers in `customs` and `goods`.

From version 101 the statistics keep the trade of every day (REQ-327): a day of `history` saves `goods` (`all`, `stock` and the figures of guests, shoppers, imports, exports and deliveries), and `trade` saves `wanted` and `ready`, per item kind.

From version 102 warehouses are a business (REQ-330): `trade` saves a list `warehouses`, one a warehouse's building (`building`, `today` and `yesterday` with `sales`, `income`, `wages`, `fees` and `sent`, `profitAverage`, `nights`, `lossNights`, `closing`), and `missedUnits`, `missedIncome`, their averages and `warehouseNights`; a project's reason may be `warehousePays`; the settings `goods` have `racksPerWorker`, `warehouseUnitsPerWorker` and `warehouseCloseNights` in place of `warehouseUnitsPerRack`.

From version 103 the numbers of the warehouses, couriers and makers that stood in the code are settings (REQ-324, REQ-325, REQ-330): `goods` has `makerStoragePlaces`, `warehouseFirstNights`, `warehouseLastNights`, `warehouseAverageDays`, `warehouseTradePercent`, `warehouseStartDays`, `unitsPer100Robots` and `pricePer100Units`, and `delivery` has `tripsForMore`.

From version 104 elevators come when called (REQ-355): the world saves `lifts`, the cars that ever moved (`building`, `car`, `floor`, `heading`, `state`, `at`, and `legs`, what it does this minute), and an elevator step saves `boards`, the minute its doors shut behind the robot, 0 while it waits.

From version 105 hospitals do the repairs (REQ-369, REQ-370): the room kind `repairShop` is gone, `repairWard` and `ward` are a hospital's rooms for patients, an item may be `kept` by a robot (a bought part, until a clinic fits it), and the settings have `body.reservePartPrice` and `items.partsPerWard`, with `wearPerWardPoint` and `wardWearRepair` in place of the clinic's.
