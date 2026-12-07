# Task R: buildings from one generator

Status: planned 2026-12-06, built by Claude in the main session (not
dispatched). Save version before: 63.

## What and why

A building's outside (`Massing.cpp`: boxes per style inside one 26 x 22 m
footprint) and its inside (`PlanFloor`: always the full rectangle, the core
fixed at the west end) do not match: a setback or twin-tower building has a
rectangular interior. This task makes **one description of a building** - its
floor plates - that the simulation, the outside, the interiors and the robots'
ways all read, so inside and outside always agree, and makes the styles
modern / neo-noir, skyscrapers included.

User decisions (2026-12-06):
- The shape **sets the rooms** (option b): a floor that is smaller holds fewer
  homes or workspaces. The simulation changes; the headless log changes.
- Right angles only, no curves: neo-noir, dystopian. Skyscrapers supported.
- Claude builds it here.

## The model (shared by sim and view)

Local meters, x along the street, +z toward the street (the plan turns half
way round when the street is to the north, as before). Envelope 26 x 22.

- **Bay**: 3.5 m along x. A home is 9.8 m deep from the corridor edge
  (z = +-1.2) to the outside wall (z = +-11). Dorm 1 bay, studio 2, one-bedroom
  3, two-bedroom 6, penthouse the whole floor (as before: 34, 69, 103, 206 m2).
- **Corridor**: always along x at z = 0, 2.4 m wide, from the core.
- **Core**: a 5 m strip of stairs and lifts across the whole depth, the same on
  every floor; `CorePlace::West` (x -13..-8, one arm east of 6 bays) or
  `CorePlace::Middle` (x -2.5..2.5, arms east and west of 3 bays). The lobby
  door is in the core's street wall. A **slim core** (twin towers) is pulled in
  to z -5.5..8.9 above the podium.
- **Plate** of a floor: bays on each side of each arm, `[east front, east back,
  west front, west back]`; a side of 0 bays leaves the corridor on the outside
  wall (a gallery). `plant` floors hold machines, no rooms (skyscrapers).
- Ground floor: always every arm full on both sides (stores, lobby).
- Workplace plates: each arm's two sides are equal or one is 0, so a
  workspace is a rectangle.
- Capacity: homes of a class = sum over sides of bays / bays of the class
  (penthouse: 1 when the floor has 6 bays or more); a class that does not fit
  falls to the next smaller one. Workspaces: 2 per arm of 5+ bays, else 1
  (capped by the `workspacesPerFloor` settings; towers 1 per arm). Stores:
  2/3 of the arm's bays per arm.

Styles (`BuildingStyle`, saved; picked by the hash `StyleOf` as before):
Slab, Setback, Terraced, Gallery, Stacked, Staggered, PointTower, Skyscraper,
TwinTowers, Shed (workshops, sawtooth roof lights). Gabled and the old Plinth,
Stepped, Tower go.

## Steps

### - [x] R1. Plates in the simulation (generation, construction, saves)
New `sim/include/mechapunk/sim/BuildingForm.hpp`, `sim/src/BuildingForm.cpp`:
`CoreOf`, `PlateOf(kind, style, id, floors, floor)`, `HomesOn`, `FitClass`,
`WorkspacesOn`, `StoresOn`. New style enum and `StyleOf` tables. Generation
(`CityBuildings.cpp`) and `Construction.cpp` fill floors by plate. Save 64,
oldest 64, fixture replaced. Tests: every style and height gives valid plates;
ground floor full; workplace sides equal or 0; generation fills floors by plate.
- Done 2026-12-06. Save 64, game 0.64.0, fixture `v64-city.json`.
  `ApartmentsPerFloor` is gone: `HomesOn(PlateOf(...), class)` replaces it.
  A workplace's height is the lowest whose plates hold its workspaces
  (`FloorsFor` in `CityBuildings.cpp`), so its style is read at that height.
  The seed town's dormitory is always a slab (its beds are counted on twelve a
  floor). `GridSizeFor` counts 8 dorm beds and 3.5 other beds a floor.
  Styles: Setback from 2 floors, Terraced, Stacked and Staggered from 3,
  Gallery 2 to 16, PointTower and TwinTowers from 8, Skyscraper from 16 at
  weight 2, Shed 1 to 3; workplaces never TwinTowers.
- Tests re-seeded because the city changed (each says so in a comment):
  `TransitGrowth.APlannedCityGrowsAGridOfLines` (seed 2),
  `Gangs.RivalMembersMeetAtGangOutings` (seed 1),
  `Gangs.OfficerCoolsTheBondToAMember` (seed 69, 100 minutes),
  `Construction.ZoningKeepsHomesAndWorkApart` (seed 2).
  `ASiteTakesTheFreePlotNearestTheMiddle` now picks the middle plot the way
  zoning does; `BuyersSkipSiteHomes` allows the robots who already lived in
  the site; `BrokenHandsAndLegsDoNotScrap` lets a repair mend a part (L12).
- Fixed on the way: a newcomer with `population.newcomerInterests` above the
  number of interests looped forever (`LifeCycle.cpp`).
- The view still draws the old massing and full-rectangle interiors until R2
  and R3; `Massing.cpp` only maps the new style names for now.

### - [x] R2. The outside from the plates (view-massing)
`MassingOf(building)` from plate runs (turned with the plan), facades per
style kit (ribbon, punched, curtain glass, fins, plant louvres), roofs on every
top (parapets, terraces, clutter, crowns and spires, sawtooth for Shed),
`SignHeightMeters` from the plates.
- Done 2026-12-06. `app/Plates.cpp` turns a plate into rectangles (core,
  front, back, corridor), the outline of outside walls and the window places
  (one a bay, lined up with the homes). `Massing.cpp`: `MassingOf(building)`
  boxes are runs of the same rectangle over floors; `FacadeOf` gives panes
  (punched, ribbon or curtain glass by style, slits on the core, louvres on
  plant floors, rails on open galleries, shop glass at street level);
  `RoofOf` gives parapets along every roof edge open to the sky (setbacks
  too), planters on habitat terraces, a machine room, tank, vents, aerial,
  dish, steel crowns on towers and a spire on skyscrapers; `DetailOf` and
  `WindowRhythmOf` are gone. `CityMassing.cpp` turns all of it with the
  plans (`Place`), as `ToWorld` turns the interiors.
- Not seen in the game yet (no screenshots without the user's say-so).

### - [x] R3. Interiors from the plates (floor-plans)
Core at its place, arms and sides, outside walls traced from the plate's
outline with windows per bay, homes per side, penthouse over any plate,
stores and workspaces per arm, galleries, plant floors. `WayOut`, `Flights`,
`ElevatorDoor` take the core's place. Layout tests over every style.
- Done 2026-12-06. `InteriorKit.hpp` has `Layout` (plate, core, bays, the
  mouth of each arm's corridor); `InteriorShell.cpp` the core at its place
  (everything of a west core moved by `Layout::Shift`), arm corridors, outside
  walls from `OutlineOf` with windows from `WindowsAlong` (the facade's
  places, so a window outside is a window inside) and plant floors. Homes go
  along every side in plate order (east front, east back, west front, west
  back); bays no whole home fits in are a locked store room. Penthouses: a
  flat on sides of 3+ bays, a suite on shorter ones, a bar on a long back
  side. Stores and workspaces are whole bays wide (`SplitBays`), shared over
  the arms by `ArmShare`; a one-sided workplace arm has a corridor and rooms
  9.8 m deep, and workspace furniture fits its width and depth.
- `WayOut`, `WayToCore`, `Flights` and `ElevatorDoor` take the
  `sim::CorePlace`; `LayoutStyleTests.cpp` builds every style, class and
  workplace at 2 to 30 floors and walks every way out.

### - [x] R4. The cutaway (view-interiors)
Opening a building: the shell of the floors below (not one concrete box), the
open floor's slab by its plate, nothing above. City view draws no interiors.
- Done 2026-12-06. `SubmitInterior` draws the `MassingOf` boxes cut at the
  open floor in the building's wall material, and the slab as the plate's
  `RectsOf`. Floors above were already hidden with the building's batch
  (blocks, facade and roof), and the city view never drew interiors.

### - [ ] R5. Docs, budget, check in the game
- Docs and budget done 2026-12-06 (guide task table, MODULES: building-form,
  plates, floor-shell). Left: look at every style in the game, outside and
  opened, by day and night, and both facings (turned buildings). Nothing of
  R2 to R4 has been seen on screen yet.

## After R: what the user asked for (2026-12-06)
The game's side of this is task S (`docs/tasks/S-kit-in-game.md`).

- Remove the Stacked and Staggered styles: the user does not like them.
  Done in the building lab on 2026-12-07 (its own style list has neither).
  The game's `BuildingStyle` still has both until the game uses the lab's
  generator; removing them there is a save change (guide rule 3).
- Lots on a 1 m tile grid (the user, 2026-12-07): a building takes a
  rectangle of tiles, like a lot in a city builder. Each style has a
  minimum lot (no 1 x 1 buildings), and some one fixed size (the police
  station); simple blocks such as dorms take any size from their minimum;
  the architect decides the layout (a luxury tower stands in the middle of a
  podium that fills the lot). New styles the user asked for: mall,
  mini-market, cinema, theater, police station, hospital, and then
  warehouse and factory; also office tower. (Parking garage and power plant
  were tried and removed on the user's word, 2026-12-07.)
- The look (the user, 2026-12-07): buildings felt too human, even Soviet;
  make every style art deco and cyberpunk. Terraces only above a solid base,
  never from the first floor. Done in the lab: art deco piers standing out
  the whole height with dark bronze panels between the windows, ziggurat
  steps at the top of each block, bronze frames on dark concrete; neon up
  the outside corners and round the roof lines (a colour per building),
  blade signs over the street, billboards, dishes and antenna arrays, AC
  units and pipes bolted onto the walls. Done in the lab on 2026-12-07 (`BuildingStyles.cpp`).
- Still too Soviet (the user, 2026-12-07): more complex decorations, made
  in Forma. Nine ornaments modelled in `assets/forma/*.forma` (Y-up, back on
  z = 0, front +z; export with `forma eval --strict --out
  assets/models/deco/<name>.obj <name>.forma`): sunburst, chevron frieze,
  relief panel, finial, arched crown, spire, portal, robot mask, vent.
  `BuildingOrnaments.cpp` places them as pieces with an `Ornament` and a
  facing; the lab fits each mesh into the piece's box. Proportions of each
  mesh are in `kModelled`: change them with the model. Not seen in the lab
  window yet (checked by rendering the assembled building in Forma).
- The user, 2026-12-07: corners and crowns did not help - removed (finials,
  arched crowns, steel fin crowns, neon up the corners; the skyscraper
  keeps its spire). What makes it Soviet is the plain square window. So:
  homes' windows framed in Forma meshes with sills and hoods (casements,
  steel panes, French doors behind a railing, one building one kind, about
  one in eight with a roller shutter down); offices (office tower,
  skyscraper) get the Panoramic kit: clear glass floor to ceiling, flush,
  panes of 3 m or more, piece kind `Panorama`; homes get air conditioners
  hung at random (under a window, in it, beside it, some with a drain
  pipe), offices none.
- The user, 2026-12-07, with photos of New York tenements: the wide steel
  windows between deco piers looked like a factory. Homes (dorm, slab,
  setback, terraced, deck access, point tower, twin towers) now use punched
  walls with narrow tall openings (1.05 x 1.75 m) and Forma sash windows:
  six over six, two over two or one over one (one kind a building; one
  building in eight keeps casements / steel / French doors), a stone lintel
  and sill (`surround`), bars on floors 1 and 2 at 55 % (3 % higher up);
  most air conditioners stand in the raised sash with folding side panels
  and a bracket (`window_unit`), some windows have a box fan, the rest
  hang on the wall. Lab colours: brick walls, stone trim, dark steel
  frames, off-white units. Deco stays a facade kit to pick in the lab.
- The user, 2026-12-07, with megacity concept art: NY windows for low
  buildings only; towers need another shape, not only other glass. The
  point tower, skyscraper, office tower and twin towers are now megatowers
  (`MegaTower` in `BuildingStyles.cpp`): blocks of 6 to 12 floors stacked,
  each 60-100 % of the tower's width and depth and shifted off the one
  below, so upper blocks overhang; 2-floor machine floors of louvres
  (`FacadeKit::Louvres`) between blocks, half as wide; one or two service
  shafts beside the tower rising 3 floors past it; each block its own
  facade (`Mass::ownFacade`): offices panoramic / strips / concrete grid,
  homes strips / grid. Steel trusses (Forma `brace`) prop every overhang;
  towers of 20+ floors send one or two beams of light up with ad panels.
  Twin towers keep their bridge, shafts front and back. Kept original:
  generic shapes, no logos or buildings copied from the art.
- The user, 2026-12-07: blocks overhung too much (1 m is fine), and walls
  may slope. A block now changes from the one below by 6 m narrower to 2 m
  wider and stands out past it by 1 m at most (a test checks 20 seeds);
  machine floors are 2 m inside both neighbours. With `bevels` on, every
  change of a megatower's wall slopes (Forma `bevel_down`, `bevel_up`):
  around a machine floor the slopes take a whole floor, so it is a waist;
  elsewhere a low bevelled edge. Braces only when bevels are off.
  Megatower walls are grey concrete (`PieceKind::Slab`), not brick.
- The user, 2026-12-07: towers came out thin; cyberpunk towers are brutal,
  one big shape, or several bodies welded into one round an inner core,
  not separate towers. `MegaTower` now fills 90 % of the lot: the
  footprint is cut into a 2 x 2 grid (3 a side from 45 m), each cell a
  body with its own tiers of 8-14 floors, 2-floor louvred waists 2 m in
  on its outer faces, its own roof (up to 6 floors under the top), outer
  faces moving 1 m at most from tier to tier; with 3 x 3 the middle cell
  is a machine core a floor above the rest. Shafts and the twin towers'
  bridge are gone; "twin towers" is now "tower cluster" in the lab.
- The user, 2026-12-07: bodies' heights must follow a rule (symmetrical or
  equal), not chance. All bodies now share one rhythm of tiers and waists
  (the waists line up round the building); a body's height comes from
  where it stands: the middle row or column of a 3-wide grid is tallest,
  each step out ends a whole tier lower (3 x 3 corners two tiers); a
  2 x 2 grid is level or, by the seed, its street row a tier lower. Grid
  cuts are mirrored about the middle, and bodies standing alike share
  facades and offsets, so every tower is mirrored left to right (a test
  checks 20 seeds of three styles).
- The user, 2026-12-07: also linear rising and rising round the circle,
  several shapes for one style. `KitParams::towerShape` (`TowerShape`;
  lab combo "megatower shape", default from the seed): level, pyramid
  (the mirrored rule above), ramp (rising a tier a step across the street
  or back from it, low end by the seed), spiral (the ring of bodies
  clockwise from a corner the seed picks, each 2-5 floors above the one
  before; a 3 x 3 grid's middle highest). `Ranks` in
  `BuildingStyles.cpp` gives each cell its steps under the tallest.
  Open: interiors for lots other than the game's 26 x 22 (the cutaway shows
  the open floor cut at 1.3 m, without rooms), and the game's city on lots.
- The user, 2026-12-07: no vertical lit sign across the dorm's windows
  (the dorm has no blade signs now; other styles keep them). The apartment
  slab, setback block and terraced became cyberpunk homes: grey concrete,
  no sash windows and no ziggurat top, and four windows of their own
  (`HomeWindow`, `BuildingWindows.cpp`; lab combo "cyberpunk homes'
  window"): glass pods 0.75 m out of the wall under a steel hood; bands of
  dark glass along each floor with a sunshade blade over them and a neon
  line under them; two narrow slits deep in each bay; square windows in
  0.5 m concrete frames, one in five behind a steel shutter half down. Each
  building wears two, by a rule: a slab the first on its long faces and the
  second on its ends; setback and terraced tiers alternate. Pipes run up the
  corners and AC units hang under the windows, never inside them. The dorm
  keeps the New York sash windows. Seen only in Forma renders of the
  pieces, not in the lab.
- The user, 2026-12-07: deck access too - it is a cyberpunk home now; behind
  its walkways it wears a flush window (bands or slits), so nothing stands
  out onto the deck. The lab got a "Structure" section: a wireframe (every
  block's edges, seen through, the solid building hidden) and block gizmos
  (edges over the lit building, hidden behind nearer blocks), each kind its
  own colour; hovering a block names its kind, ornament, floor, size and
  place (`LabLines.cpp`).
- The user, 2026-12-07: no clutter on the dorm; interiors for the lab's
  homes, built here; new furniture modelled in Forma. Dorm, slab, setback,
  terraced and deck access now have rooms (`LabInterior.hpp`): a core
  (dog-leg stair, one or two lifts) in the part every floor shares, a
  corridor through it (deck access: homes open onto the walkways through
  glass doors in the facade), homes cut on the facade's bays (a dorm room a
  bay; corner flats of three bays, studios or flats of two or three between,
  by the seed); shops and a lobby on a shopfront's ground floor. Floors that
  step in at the top (ziggurat steps) have no rooms, and the dorm lost its
  ziggurat. Seventeen pieces of furniture in `assets/forma` (beds, sofa,
  desk, chair, wardrobe, kitchen, fridge, table, toilet, shower, basin,
  wall screen, shop shelf and counter, bench, plant); lit parts are their
  own mesh (`<name>_accent.obj`), glowing in the building's neon. Rooms
  are furnished by kind, a piece only where it fits. Open: the game does
  not use these interiors yet (the sim's home counts would come from them,
  a save change); offices, megatowers and public buildings have none.
  Seen only in Forma renders, not in the lab.
- Exteriors as elemental blocks, not boxes with windows stuck on them:
  slabs, piers, sills and lintels, recessed opaque glass with mullions,
  fins, parapets. Tried out first in the building lab
  (`mechapunk-buildings`, `app/BuildingKit.cpp`); the game does not use it
  yet. The cutaway draws the floors below the open one with the same pieces,
  not lit wall boxes.

Interiors as an architect's problem (2026-12-07): each floor is solved on its
own area. Core, corridor and (dorm) shared kitchens and shower rooms first,
sized by the floor's residents (`dormPerShower`, `dormPerKitchen`); then each
strip of bays is a bounded knapsack over the home types still wanted
(`KitParams::demand`: studio, one, two, three bedrooms), a type's least bays
coming from its rooms' least widths and areas at that strip's depth. Bays
left make homes bigger; big homes take corners; the top floor favours big
flats. Furniture is a layer laid out room by room. The lab sets the demand
with sliders; the sim's housing market should set it later.

Forma models: export them with `python scripts/export_forma.py [names]`, never
`forma eval --out` alone: its OBJ has no UVs, the engine's tangents come out
zero and the geometry pass turns the mesh black (only emissive parts show).
Rooms have a most width as well as a least: extra width becomes more rooms
(studies, a sleeping niche, storerooms), extra depth rows of dining space
and dressing rooms or studies; a home that grew past its least takes the
biggest type it fits. Tall furniture keeps 0.9 m off the windows. A dorm's
shower room has toilet and shower cubicles (2 m partitions).

Workplaces and venues (the user, 2026-12-07): every lab style has an
interior now
(`LabInteriorWork.cpp`). Open plan: the core where every floor with rooms
overlaps, beside it a bar of closed rooms (restrooms with cubicles,
meeting rooms, cells behind bars, treatment rooms, stock rooms) as many as
leave 3 m of open floor round them, and the rest of the floor open zones
furnished by the style (offices: desk pods; mall and mini-market: shelf
gondolas, tills by the street; police: desks, cells; hospital: wards;
the ground floor along the street a lobby, its counter before the core).
Machine floors of megatowers hold plant. Halls are one room: workshop,
production hall, racking, a multiplex cut into screens of about 20 m, a
theater's stage and its auditorium; seats rise row by row in blocks of
18 with aisles. New Forma meshes: workbench, machine, rack, seat row,
hospital bed. Seen only in Forma renders, not in the lab.

Towers of homes (point tower, tower cluster; the user, 2026-12-07;
`LabInteriorTower.cpp`): the podium is open plan (a market on the street, a
foyer, offices above with restrooms and a meeting room), machine floors
plant. Above, the architect searches corridors at every depth before and
behind the core (a spur from the core's face where one stands off it, a
link beside the core joining two) and keeps the layout whose homes reach
the windows without running deeper than 12 m, with the fewest store rooms
taking windows; the core itself goes where the tower's floor shapes lay out
best (the middle, corners or side middles of the tiles all floors share).
From each corridor runs of the same depth go out to the windows and to the
homes' architect (`CutHomes`, demand shared up the tower); a run at a
corridor's end takes in the floor beyond it; a wing deeper than 12 m with
windows down both sides gets a corridor down its middle and homes turned a
quarter either side (`LabUnit::turned`: their frame runs u along z, v
along x). Runs with no window at the far end become tenants' store rooms
of about 6 m; the windowless middle of the 40 m deep cluster floor is all
store rooms. A core before its corridor is drawn turned round. Seen only in
Forma renders.

Doors (the user, 2026-12-07): every door gap of a lab interior (a wall's
gap under a lintel, a room's door in a home) gets a `door_frame` (kind
Frame) and a shut `door` leaf (kind Furniture, so the open floor keeps
it), both Forma models fitted to the gap and the wall; where two walls on
one line share a gap, one door. Deck access homes open through the outside
wall and have none yet.

The mall is a shopping centre (the user, 2026-12-07; `LabInteriorMall.cpp`):
a street 6 m wide across every floor behind 12 m deep front shops, the
glass atrium joining it to the doors on the ground floor (a void above);
the core and restrooms open on the street in the middle with back of house
behind; west of them the anchor (a supermarket on the ground floor, a
department store between, a cinema's foyer and screens on top), east on
top a food court (kiosks along the back, tables before them), and between
shops about 10 m wide with 8 m stock rooms behind. Shops have trades
(`LabSpace::Boutique`, `Cafe`, `Bar`, `Shop`; `IsShop`) from the lot's
seed, open right across their fronts; the street shops under homes get
trades the same way. New models: clothes_rack, cafe_table, stool,
bar_counter, bar_shelf, food_counter. Seen only in Forma renders.

Stairs (the user, 2026-12-07): the core's dog-leg stair is the same on
every floor (`StairOf`: in the core all floors share, never turned round
with the lifts), its risers even so the second flight lands on the next
floor, and each slab and floor finish has a well over the flights coming up
from below (`StairWell`), so the stair climbs the building as one. No wall
between the flights: handrails on posts along both flights' open sides, the
half landing and round the well; a landing on the floor before its foot;
its back to the core's wall away from the corridors (`Stair::flipped`), the
lift shafts turned with it on every floor.
