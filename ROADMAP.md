# Mechapunk roadmap

Where the game and its engine stand, and what is left, as of 2026-12-22,
audited against the code. Plans for every remaining task, cut into steps
that fit a small model, live in the requirements registry - the index
`docs/REQUIREMENTS.md` and the per-feature files under
`docs/requirements/` (REQ-242..REQ-316; read one feature file or grep a
REQ id, never every file), indexed by `docs/IMPLEMENTATION_GUIDE.md`. The
2026-12-22 audit marked seven of those REQs Implemented (243, 245, 246,
248, 249, 250, 255), six more landed on 2026-12-23 (264 to 269), seven on
2026-12-24 (270 to 276), and eight were added on 2026-12-25 for animated
robots (277 to 284), which all landed the
same day, and seven on 2026-12-26 for building levels of detail (285 to 291);
six are open and one (REQ-263, items) is paused. The retired task
files are in git history.
The goal is a cyberpunk robot city at Dwarf Fortress level of detail: every
building, room, store and robot can be seen and inspected.

## Repositories and workflow

- **Mechapunk** (this repo): the game. `sim/` is the headless simulation
  library, `app/` the game window, `tests/` the GoogleTest suites
  (`sim_tests`, `layout_tests`) and save fixtures. Finished work is pushed
  straight to `master`, with no pull request.
- **NEE** (`external/NEE`, also `C:\Users\lemio.BEHEMOTH\Projects\NEE`): the
  engine, consumed as the editable Conan package `nee/0.1.0`. NEE `master`
  stays engine-only and generic, and every change goes through a pull
  request on GitHub (`Lemiort/NEE`) with CI and linters (Black, Ruff, mypy,
  Prettier, markdownlint). Once a NEE PR is merged, update the submodule
  here.
- UI uses plain Dear ImGui calls (`Begin`/`End`, `PushID`/`PopID`), never
  RAII wrappers around them. NEE's `ImGuiOverlay` is fine.
- Saves are glaze JSON; only the current version loads (older migrations
  were removed). Any change to saved state bumps the save version and
  replaces the fixture (see
  `tests/fixtures/saves/README.md`). The current save version is 84, game
  version 0.84.0.

### Building and testing

```bash
conan install . --output-folder=build --build=missing --build=editable -pr:a mingw
cmake --build build/build/Release
ctest --test-dir build/build/Release --output-on-failure
```

The build tree is `build/build/Release`. `build/build` is not a build tree.
The game build rebuilds `external/NEE/build/Release` first. Quit a running
`mechapunk.exe` before building, or the link fails.

- `build/build/Release/mechapunk.exe`: the game. A bare launch shows the
  main menu (task AJ3); any option skips it. It continues
  `%LOCALAPPDATA%\Mechapunk\mechapunk-save.json` (task AJ moved the save out
  of the working directory; a first start moves an old save there). To leave
  the save alone, use `--new --save <scratch file>`.
- `build/build/Release/mechapunk-sim.exe --seed N --robots N --days N --quiet`:
  headless run with daily statistics.
- `build/build/Release/mechapunk-buildings.exe`: the building lab, one
  building with every parameter of its generation in the UI.
- In-game checks: `tools/drive-game.ps1` sends clicks, keys and F12
  screenshots to the running game. Its comments explain how. Screenshots
  land in `build/build/Release/screenshots/`.

### Releasing

`scripts/release.ps1 <version> "<notes>"` is the ritual (task AJ7): pick the
next version number, run the script with the release notes, and it
reconfigures the build tree with `-DMECHAPUNK_VERSION`, builds the bundle,
hashes the zip into a `.sha256` beside it, asks, and `gh release create
v<version>` tags and publishes the release with both assets. A version that
is not X.Y.Z, or whose release already stands, is refused before anything
builds; `-Confirm` skips the asking. The build tree keeps the released
version afterwards - the next release simply picks a newer number. Players
see the Update button on their menu (task AJ), and updating stays optional.

## Milestones

| Milestone | State |
| --- | --- |
| M1 Headless sim | Done: ids, clock, seeded PCG32, city graph, home to work to home, CLI runner, save v1 with fixtures and determinism tests |
| M2 See it | Done: buildings and robots drawn, smooth movement, picking, inspector, time controls |
| M3 Needs and the economy | Done: charge, condition, social, fun; wages, rent, debt, venues, evenings out, days off |
| M4 Social life | Done: interests, talks, bonds (friend, close friend, rival), memories. The chronicle is saved and searchable: the Statistics Chronicle tab lists newest first, with group, day-range and name filters (task C, REQ-022) |
| M5 Atmosphere | Done: day and night, neon signs, street lamps, room lamps, walking animation, emissive surfaces, HDR, tone mapping, bloom, weather and rain |
| M6 Scale and depth | **Partly done**: simulation on a worker thread, breakdowns and repairs (wear, clinics, black markets, scrapping, newcomers), a closed economy with banks, a central bank, corporations, property, venue staff, daily budgets and a market price for supplies, venues and workspaces opening and closing with demand, City Hall with taxes and support, a central bank rate, daily statistics, police officers who patrol venues, and metro drivers who walk to their trains and drive them. Since then: organization pages and links everywhere (task A), gangs (B), the chronicle (C), construction and a town that grows from one dormitory (D, K), body parts (L), track as Bézier segments with a timetable (N), booked routes with elevators and train places (O), ten building styles from floor plates (R). **Open: the sanitized test build (U1 = REQ-242), the business remainder (REQ-244, 247, 251, 252), venues in construction (REQ-253, 254, 256, 257; V3 landed), the object viewer (REQ-258..261, 293..296), Z7's rest rule (REQ-262); items (P) is paused (REQ-263)** |

Also done since the plan was written:

- Careers and moving house: promotions, firing, rehiring, evictions.
- A closed economy. Credits only move between accounts: corporations own
  every workspace and venue and pay wages; venues, utilities and the metro
  buy supplies from industry; robots own their homes or rent, buy and sell
  apartments, save at banks and borrow. A central bank creates money only
  when a bank runs short, or for a newcomer's savings, and logs every
  credit. Statistics of money, wealth, work, wellbeing, relationships and
  property are kept daily and charted in the Statistics window (T).
  Venues have staff on shifts (a barman behind the bar, a cashier at the
  till) paid from their takings. Robots spend on a daily budget from their
  pay and from savings beyond a rainy-day target, and supplies have a
  market price that follows industry's books.
- Classes of home, each bigger and dearer: dorm rooms (34 m², twelve a
  floor), studios, one-bedroom and two-bedroom flats, and penthouses that
  take a whole floor. A new city starts everyone in the city housing
  office's dorms; robots rent their way out, friends share a flat with a
  bedroom each, and robots with a job buy their first home with a mortgage.
- Prices that follow demand: each venue's price rises a point a night while
  it is packed and falls while it is quiet, market rents of each class
  follow how many homes stand empty (and home prices with them), and banks
  ration mortgages to what they can spare.
- Venues and workspaces open and close: a venue quiet for ten nights with
  its prices cut closes and lays off its staff; a workspace under half
  staffed closes while hardly anyone is out of work. Empty ground-floor
  units open as the venues the city is short of, or as workspaces in
  workplaces while many robots look for work. The city view follows: store
  signs, lights and interiors change with the units.
- City Hall: it owns the dorms and the metro, takes a tenth of every wage,
  a property tax on homes and a fifth of corporate profits, supports every
  robot out of work, and spends what it can spare on public works, which
  buy supplies from industry.
- A central bank rate: up while the central bank has to create money, down
  while it need not. Banks lend at the rate plus a margin, pay savers half
  of it, and grant mortgages only while the interest is a third of pay or
  less, so a high rate cools lending.
- Transit: an elevated metro on a timetable. Every station row and column
  is a line with two tracks, on two levels so lines cross. Two-ended trains
  turn back over a crossover in the tail track past each end station, run
  from 05:00 to 01:00, and sleep in a depot past each line's first station.
  Riders wait for the next train and change lines where two lines cross.
- A city of 10000 robots by default, rising toward the middle: habitats up
  to about thirty floors, office towers up to about twenty. Only the neon
  and street lamps nearest the camera are real lights. Everything that
  never moves (streets, lamps, parks, stations, and each building's block,
  windows and signs) is drawn as static mesh batches, culled by the view
  (NEE #71): the whole city at night runs at about 55 fps at 10000 robots
  and 87 fps at 6000, against 26 and 40 before.
- Parks on free corners.
- Carried items and table props.
- Robots walking through doors, corridors and stairs.
- Cutaway interiors for every floor.

## Engine work from the plan

| # | Engine PR | State |
| --- | --- | --- |
| 1 | `nee` library target | Done (NEE #58) |
| 2 | Fixed-step clock, pause, time scale | Done (NEE #59, #63) |
| 3 | Instance handles with generation counters (closes #31, #34) | Partly: static geometry is uploaded once as `MeshBatch`es (NEE #71); per-frame meshes are still resubmitted |
| 4 | Bounds and frustum culling (#39), renderer statistics (#42) | Done for opaque meshes and batches (NEE #71) |
| 5 | Input action mapping, orbit and free-fly camera controllers | Not done in the engine; the game handles its own camera |
| 6 | Picking ray against bounding boxes | Done in the game (`CityView::PickAt`), not in the engine |
| 7 | Versioned serialization | Done in the game (`sim/src/Save.cpp`: migrations, temp-file-then-rename write). Rotating autosaves are missing |
| 8 | Dear ImGui overlay | Done (NEE #62) |
| 9 | Keep the node hierarchy on model import, for rigid-part animation | Not done. Robots and furniture are box props in `app/Props.cpp` |
| 10 | Look: emissive G-buffer channel, HDR, bloom, tonemapping, instanced light volumes or clustered lighting, particle fix (#29) for rain | Emissive (NEE #65), HDR and tone mapping (NEE #66), bloom (NEE #67), particles (NEE #68) and NaN-safe lighting (NEE #69) done; more lights not done |

Also done in NEE beyond the plan: screenshots (#60), distance-field text
(#61), the Conan package (#64), and skipping dark lights (#63).

The open NEE architecture-review issues are #20, #24, #27 and #29–#43.
#43 is the tracker.

## M5 (atmosphere), done

Done as separate NEE PRs, each generic and with tests, then used in the
game:

1. **Emissive channel.** Done (NEE #65): an emissive texture times an
   emissive color per material (`SetEmissiveTexture`, on the last texture
   unit, white by default; `SetEmissiveColor`, black by default), a sixth
   G-buffer attachment, and the light accumulation target starting from the
   emissive light before lights add on top. The NEE demo has an "Emissive
   buffer" render mode. In the game, neon sign panels, lit windows (four in
   ten), station signs, train strips, lamp bulbs, screens and status lights
   glow, dimmed by day through `MaterialPalette::SetGlow`. Sign point
   lights dropped from 2.5 to 0.03, so they only light a pool around the
   sign. The game uses the color only, since each glowing part is its own
   box.
2. **HDR and tonemapping.** Done (NEE #66): the light
   target is RGBA16F and a fullscreen pass tone-maps it with exposure and
   None, Reinhard or ACES (`DeferredPipeline::SetToneMapping`). The game
   uses ACES at exposure 1, with a Display panel to change both live.
   Light powers were left as they are.
3. **Bloom.** Done (NEE #67): `BloomPass` downsamples the
   light above a threshold through half-size levels and upsamples it back,
   and the tone-mapping pass adds it times a strength
   (`DeferredPipeline::SetBloom`). In the game, neon, bulbs and screens
   glow at three times their color, so they pass the threshold of 1 while
   lit windows don't, and bloom strength is 0.4. The Display panel has
   bloom strength, threshold and radius sliders.
4. **Rain.** Done. The particle system is rebuilt (NEE #68): GPU
   particles born in an emitter box, with velocity, jitter, acceleration
   and lifetime, drawn as camera-facing quads or streaks through
   `RenderQueue::SubmitParticles`. The sim has weather (save version 8):
   spells of dry weather and rain picked from the seed. The game draws rain
   as `RainEffect` around the camera's focus, sized by zoom, and dims the
   sun and sky while it rains. Wet streets arrived 2026-12-19:
   screen-space reflections run in the city renderer, and while it rains
   streets, walls and grounds mirror the city, wet surfaces reflecting
   more than dry ones (REQ-202..REQ-205). Robots still do not react to
   rain.
5. **Sky.** A procedural sky with sun, moon, stars, the city's glow and
   rain clouds, which the lights follow (NEE #72, open; the game points at
   its branch until it is merged).
6. Optionally, more point and spot lights: the game's lamp pool is 32 for
   the open floor. That would need instanced light volumes or clustered
   lighting.
7. **PBR materials.** Done (NEE #77-#83, steps 1-5 of NEE's
   `docs/pbr-plan.md`): linear light with an sRGB frame, glTF
   metallic-roughness materials, Cook-Torrance lights in photometric units
   and a camera exposure. The game names a `Finish` (matte, satin, gloss,
   metal; `app/Finish.hpp`) on kit pieces, metro pieces, train pieces and
   props, and `MaterialPalette` makes a material per colour and finish.
   Colours stay written as they show on screen (`LinearColor`). The light
   values keep their old scale: a directional light's colour is how bright
   a white surface facing it shows (`LightOn`, pi lux each), point and
   spot intensities are in world units (`WorldIntensity`), both 2.5 times
   brighter to give back what the game's dark paints lose in linear light,
   and the camera stays at EV100 0. Checked in game against the 6 December
   look-at shots (morning, dusk, night, noon). Street lamps and train head lamps now fall off with
   distance, set to match their old brightness under the lamp and half way
   down the beam. Real daylight, lux and an exposure that follows the time
   of day are still to do, as is light from the sky on unlit sides (NEE
   step 6): until then bare metal (rails, wheels) shows dark except where
   it catches the sun.

   Surfaces carry scanned texture sets too (Poly Haven, CC0, 1k;
   `assets/textures/pbr`, credits there): a `Pattern` beside the finish
   (brick walls, concrete slabs, parapets and viaducts, gravel roofs,
   asphalt roads, paving, grass; laminate floors and upholstery inside),
   drawn by `shaders/Textured.fsh` projected from three sides at its real
   size, so no mesh needs UVs. The look's colour stays the surface's
   colour: the texture is divided by its own mean and adds only grain,
   bumps and roughness. Paint, steel and inside walls are plain colour in
   their finish; the metro car's shell, mask and doors are `Lacquer` and
   shaded smooth (`SMOOTH` in scripts/export_forma.py). Furniture with
   padding has a `<name>_soft` model drawn in fabric (bedding on beds),
   fitted with its frame. `--look-at 12:00c` takes close shots (40 m),
   `21:00i` opens a habitat. Brick is chosen by piece kind, not by the
   building's style: a glass tower's solid walls are brick too.

## Recommended next

The open tasks and their order are in section 8 of
`docs/IMPLEMENTATION_GUIDE.md`. In short: U1, the one-command sanitized test build
(REQ-242);
(V, venues in construction, REQ-253..REQ-257, is done, 2026-12-30, with the special buildings of growing towns, REQ-320 and REQ-321); (W, the object viewer, REQ-258..REQ-261 and REQ-293..REQ-296, is done);
(CC, the civic centre, REQ-302..REQ-316, is done, 2026-12-29); then the rest of Y (Y2 → Y5 → Y9 → Y10: REQ-244, 247, 251, 252); then
Z7, the rest rule (REQ-262). P (items) goes on as goods and trade: use and
shopping (REQ-322), customs (REQ-323), making (REQ-324), couriers (REQ-325),
exports (REQ-326) and the figures (REQ-327) are done, 2026-12-30
(`specs/012-goods-and-customs/`); dropped body parts and clothes stay with REQ-263.

## Known gaps and rough edges

- Towns have more robots out of work since goods are paid for: 4.6% after 120
  days (seeds 1 to 100; 4.4% over 400 towns, 4.1% before factories worked in their halls) against 3.7% before REQ-322, and
  `GoodsClaims.TownsGrowAsBeforeGoods` allows 5%. They grow to 1,153 robots,
  99% of what they did.
- The street view at noon is right at its limit of 16.7 ms: 15 to 16.8 ms in the
  four cities of `scripts/speed_check.py`, by what else the machine does. Half
  a millisecond more would put it over for good.
- A city of 30,000 robots is at its limits of speed (REQ-300) by its layout: the
  more venues, the slower. Seeds 1 to 6 ran 115 to 186 minutes a second with
  supermarkets and 150 to 177 before (limit 140), and the city
  `scripts/speed_check.py` makes 139, its worst minute 859 ms (limit 800);
  before it 154 and 766 ms. Robots who go out weigh every venue of the city.
- Making a city of 30,000 robots takes from 18 to 54 seconds by its layout on a
  busy machine, nearly all of it the first commutes: each asks the timetable
  from midnight on. The city `scripts/speed_check.py` makes takes 21 s with
  nothing else running (limit 30).
- Tall habitats have bigger stores rather than more of them, so busy
  stores hold more guests than their seats and spots; a retail podium
  (stores on the first floor too) would fix it.
- The lit windows do not follow which apartments are really occupied.
- Workplaces sit in the east half, where only the western edge is central,
  so office towers are lower than the tallest habitats (the homes-west,
  workplaces-east weight lives in `sim/src/Zoning.cpp`).
- Indoor walks avoid walls (checked by `layout_tests`) but can clip through
  furniture in some rooms, such as charging bays with no aisle.
- Shopping bags show only while walking straight out of the shop.
- Robots never change jobs: a robot looks for work only while it has none,
  and takes a random opening (a place in a crew room first, so the trains
  get drivers); newcomers arrive only while there are openings and free dorm
  beds, so a town without jobs stops growing. Planned: salary dynamics, where an organization short of workers
  raises its pay and one with too many lowers it, and employed robots move
  to a better-paid job, so labour moves where it is needed.
- A town's Metro Authority pays its six drivers per depot far more than a
  small town's fares bring in (240 a day against about 24 at 285 robots), so
  it lives on bank loans and its pay slides to the minimum. City Hall covering
  the metro's losses, or opening the first line later, would fix it.
- The economy settles with industry paying near full wages, but banks lend
  more than they hold, so the central bank creates money slowly, and wealth
  inequality creeps up as owners pull ahead of robots still in dorms.
  Inflation also runs about 10%/yr against the 1% target: the policy rate
  moves only one step a night and small towns with few venues swing, and a
  365-day run reached a price index of 1582 with the central bank stuck at
  its maximum rate (`docs/requirements/economy-and-banks.md`). The
  Statistics window (T) shows it all.
- From above, the upper deck of a station hides the lower level's trains.
- Gang crime works in a running city (task B14, REQ-012, REQ-013); the
  residue is rare rival meetings next to the day's talks, and few
  officers - about 9 at 10000 robots.
- Habitat redevelopment rarely fires in a 40-day window at 10000 robots:
  no demolition ended inside the window, so no rebuild started and the
  counter stayed 0 (`docs/requirements/construction.md`).
- After the venue styles lengthened walks (city blocks grew from 80 m to
  140 m), robots ending a fortnight with a need at zero rose from 27 to
  100 of 300 on seeds 1-12 - worth a balance look
  (`docs/requirements/buildings-and-kit.md`).
- The "every class of home" functional claim passes only 13 of 20 seeds:
  no penthouse on seeds 6, 7, 9, 13, 14, 18, 19
  (`docs/requirements/testing-and-tooling.md`).
