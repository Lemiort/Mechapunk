# Research: Building Levels of Detail

What is known before the work starts, and the decisions taken from it. "Measured" means timed or rendered in a hidden window on the development PC (RTX 5070 Ti, Ryzen 5 7600, 1600x900, the user's graphics settings) with the reference city, its simulation paused and no panels. "Read" means read in the code, not run.

## Where the time goes today (measured)

- The city is 23,694 static batches with 1,637,492 pieces, 39.0 million triangles, 91 materials and 27 models. Only 109 pairs of model and material exist, but every building has batches of its own, about 22 each; 62% of batches hold 16 pieces or fewer.
- A draw call costs about 3 µs of processor time. The whole city at noon takes about 72,000 of them, because the shadow cascades draw the buildings again.
- Pieces by kind: window frames 524,608, slabs 403,167, glass 242,338, panorama glass 178,885, clutter 40,056.
- The metro viaduct is a model of 578 triangles, placed 21,359 times: about a third of all triangles.
- The two far shadow cascades cost about 42 of the 66 ms of the street view.
- Turning reflections off saves about 1 ms; lights and preparing the frame cost about 5 ms of processor time each. These remain after this feature.

## The facade tile test (measured, 2026-12-25)

Boxes with repeating facade tiles took the place of all buildings whose middle was more than 400 m (or 200 m) away. Nearer buildings had all their pieces; there was no medium level. The viaduct was drawn as today.

Milliseconds per picture:

| View | Noon: real | Noon: 400 m | Noon: 200 m | Night: real | Night: 400 m | Night: 200 m |
| --- | --- | --- | --- | --- | --- | --- |
| Whole city | 203.4 | 27.4 | 27.2 | 81.6 | 19.2 | 19.6 |
| District | 79.1 | 30.4 | 27.1 | 22.0 | 19.1 | 18.1 |
| Low | 59.9 | 28.3 | 26.2 | 21.5 | 17.1 | 16.9 |
| Street | 57.0 | 27.8 | 25.9 | 18.5 | 16.8 | 16.9 |

- 1,036 buildings with 14,040 walls needed 35 tiles, 58 draw calls and 588,000 triangles. The whole city was one group, not split into districts. Building it took about 0.5 s, so about 0.5 ms a building.
- Baking took 28 s without any attempt to be quick.
- The city has 10 of the 18 styles. The other 8 are untested.

What the pictures showed:

| Finding | Cause | Answered by |
| --- | --- | --- |
| At noon, 400 m: shape, colour and window rhythm match; a little softer, no antennas | small pieces are left out | accepted |
| At noon, 200 m: blur, missing roof clutter, plain ground floors | too close for tiles | the medium level |
| Lit windows are not the real ones | the shader drew lots per cell | R4 |
| Office towers too bright at night; average brightness of the city view 5 to 11% too high, by colour channel | whole office floors lit by chance, light baked into the tile | R4 |
| Distant walls glow brown instead of showing points | the lit share was averaged once panes shrank under a pixel | R5 |
| A tile photographed straight on shows no window reveals and wrong rooms | rooms and niches depend on the angle | R3 |
| Tiles of blocks that touch other blocks came out empty | the photographed wall was hidden | R3 |

Not tested: the switch in motion, the medium level, changes to a building, districts.

The test's source and pictures are kept outside the repository in `build/facade_test/`.

## The trial (measured, 2026-12-26)

The numbers are in the REQ-285 entry of `docs/requirements/building-levels.md`. What it changed in the decisions below:

- **R2, trim**: only frames that do not stand on a roof. Without clutter, white air conditioners, pipes and roof vents vanish visibly at 100 m. Masts stay for the same reason. The simple form keeps clutter longer than 0.5 m, air conditioners as plain boxes.
- **R3, tiles**: 111 kinds of wall, not 35, because room and block are part of the kind. They are layers of an array texture and need no borders. Pieces drawn as boxes stay out of the bake. Walkway sides have no tile: their doors follow the flats, so their pieces are drawn as they are. Porticoes are boxes too.
- **R4, roof lights**: only the shed has them today; the kit's own warehouse and factory features are never called.
- **R4, rounding**: panes stand on whole centimetres, where processor and graphics card can round to different sides. Adding 0.0137 steps in both places removed every difference of colour. The game's window shader needs the same line, which changes the colour of a few lit windows once.
- **R6, R7, districts**: 400 m is the best of the three. Its 526 draws for the whole city are over the 300 hoped for, and its longest rebuild, 3.6 ms, is over 2 ms. Most of the draws are the boxes; T040 has to spread a rebuild or join the boxes. (Done in T040: each building's boxes are kept ready as instances by mesh and material, so joining is a copy; the longest district takes 0.62 ms.)
- **R4, rooms**: the light's colour is not enough: a window is as bright as its curtains and room let it be. The map also holds each pane's dice (8 bytes a pane, about 11 MB for the reference city), the tile says where in its pane a texel lies and how large the pane is, and `SimpleFacade.fsh` draws the room with the functions of `InteriorWindow.fsh`. The tile's picture of lit rooms falls away. No cost in time could be told from the differences between runs.
- **R9, viaduct** (measured before its cells): leaving it out more than halves the triangles but saves only about 1 ms.
- **Where the time went** (noon, levels on, before REQ-286 and REQ-290; the trial's part `c` leaves out one thing at a time): about half of every picture was the sun's shadows. By object: buildings about 5 ms in the whole city and 7 to 9 in the other views; robots 0 and 6 to 8; street pieces about 10 and 3, in 1,797 batches; trains and other single models about 8 and 7; viaduct and rails about 2 and 4, one batch each for the whole city. Lamps, reflections and the size of the shadow maps cost next to nothing.
- **What followed**: squares of 400 m for street pieces, squares of 200 m for track. All views are then at 17 to 31 ms at noon. Left for later, and outside this feature: the 5,678 single models of trains, and the shadows of robots.

## The shipped tiles (measured, 2026-12-26)

- **66 tiles for all 18 styles**, 6.6 MB of files, about 80 MB of graphics memory. The room behind a window is no longer part of the kind, because the shader draws it. Walls with and without windows are separate kinds.
- **Repeatable**: two bakes give the same bytes, since every piece is drawn on its own in a fixed order. Overlapping surfaces look different when the order changes; that is also the 0.03% difference between two runs of the trial.
- **Photographed** are only the pieces within 1 m behind and 3 m before the wall, so nothing stands in the way and no wall has to stand free.
- **Floor height**: the examples must have the city's 3.2 m (`PlanParamsOf`), not the lab's own height for a style. Otherwise windows sit at the wrong height in sheds, malls and factories.
- **No tile, drawn as pieces**: walkway sides, open parking decks, and the slopes and struts round a narrower floor.
- **Seen from 400 m**: every style over three buildings each keeps its colour within 2% of the whole picture. Fewer window frames glint in the sun, so facades with many frames look calmer.
- **Panes**: 14,761 compared on generated buildings of all styles, 6 lit wrongly, 122 without a pane at that spot in the simple building, most of them in slabs, setback and terraced blocks. With another seed it was 2 and 314 of 15,219. T036 found the reason: the comparison's pixels were 10 cm, and the glass of a slit is 13 cm wide, so it was missed by chance. With finer pixels 43 of 37,701 differ.
- **Times** (noon, levels on): 17.9 ms city, 29.0 district, 28.0 low, 28.4 street.

## Decisions

### R1. A level for a whole building, chosen by the game

- **Decision**: each finished building has one level: full, medium or simple, from the distance between the camera and the nearest point of the building's box. Going to a simpler level happens 10% further out than coming back. An open building has no level: it is drawn as today.
- **Rationale**: the engine picks levels per batch, so one building could mix them. The distance is cheap: about 1,000 boxes a picture.
- **Alternatives**: size on screen instead of distance (equal here, because the field of view does not change); a fade between levels (needs a new shader in every pass; kept in reserve if the user finds the switch distracting).

### R2. The medium level uses the batches there are

- **Decision**: a building's batches are split into those it always needs and those of frames, trim and small clutter. Medium submits only the first. Batches are kept by building, so that a picture walks over buildings and not over 24,000 batches.
- **Rationale**: no second copy of the pieces, no loading, and the change is one decision per building.
- **To be settled by the trial**: which kinds count as trim (starting with `Frame` and `Clutter`, which are 565,000 of 1.64 million pieces), and whether the medium level is cheap enough. In the test, about 160 buildings stood within 400 m in the low and street views and kept all pieces, and the target was still met.

### R3. Tiles are baked by a tool from the real pieces and shipped

- **Decision**: a tool in the repository renders a patch of up to 4 by 4 window cells of a real wall for every kind of wall and writes the tiles as image files with a catalogue ([contracts/facade-tiles.md](./contracts/facade-tiles.md)). A kind of wall is: style, facade kit, home window, room type behind the windows, kind of block, walkway side or not. The tool generates buildings of all 18 styles itself instead of reading a city. It renders from two sides and a little above, averages them, and only uses walls that stand free.
- **Outdated tiles**: the catalogue holds a fingerprint of everything a tile depends on: the pieces and colours of its example wall, the room pictures and the shaders. A unit test works it out again without a graphics card and fails with the command to run.
- **Rationale**: asked for by the user; the game starts without baking, and every player sees the tiles that were approved.
- **Alternative**: baking on the player's PC at the first start after an update. It would need no fingerprint test, and FR-017 allows the time, but every graphics card would make its own tiles and a failure would show only at a player's. Kept as the way out if the shipped tiles become a burden.

### R4. The same windows are lit, from a map of windows

- **Decision**: when a building is added, each of its panes is known with its floor, number and place. `WindowLit` says whether it is lit, as today, and the light's colour follows from the pane's place by the same hash as in `InteriorWindow.fsh`. The results go into a small texture, the window map: one texel for each window cell, one byte for each of up to four panes in it. A wall's texture coordinates count window cells and start at its place in the window map, so the whole part finds the texel and the rest finds the place in the tile. The tile says which pane a point belongs to.
- **Rationale**: exact by construction, which chance per cell can never be. About 421,000 panes need a few MB. Lit windows do not change during the night; only their strength does, and that is one number for the city as today.
- **Glass off the walls**: the roof lights of sheds are panes too, but lie on no wall. They become boxes of the simple form, lit by the same rule.
- **Consequence**: tiles hold the room without its light; colour and strength come from the map.
- **Risk**: the hash in the shader rounds a position down, and the processor may round a pane on the edge the other way. The trial counts such panes. If there are any, the full level gets its colour from the same calculation.

### R5. Far windows stay points

- **Decision**: which pane a pixel shows and whether it is lit is read without any averaging, while the wall's colours are averaged as usual.
- **Rationale**: this is what happens today: a pixel shows the one pane in its middle, which gives separate points. Averaging made the brown glow.
- **Consequence**: points twinkle when the camera moves, as they do today (FR-011 allows no more than that). The trial compares both in motion.

### R6. One wall material, simple meshes per district

- **Decision**: all tiles lie in one picture, so all walls share one material. Which tile a corner of a wall uses travels in the vertex's tangent, which walls do not need: it follows from the normal. Boxes in plain colours (roofs, parapets, roof gear), neon and signs are merged by material. The simple buildings of a square of the city, a district, form one mesh for each material.
- **Rationale**: the test had one group of 58 draws. The same 35 tile materials split into 60 districts would be 1,000 to 2,000 draws in each of up to 5 passes, more than the time left. With one wall material a district needs about 5 to 10.
- **How it fits the engine (read)**: a material may bring its own shader for the geometry pass, including the vertex half. The depth pass of the shadows reads positions only. `Mesh` takes data made by hand.
- **To be settled by the trial**: the size of a district (200, 400 or 800 m) and space around each tile against bleeding.

### R7. Changing a district

- **Decision**: each building keeps its simple form as plain data, about 570 triangles. A district's meshes are put together again from the forms of the buildings that are simple now, whenever one joins, leaves or changes.
  - A building that is built, changed, demolished, opened or closed: in the same picture (FR-014).
  - A building that only changes level: at most 2 ms a picture, nearest district first. Until then it keeps its old level, which is a correct picture of it.
  - The camera jumps: everything at once, in that picture.
- **Rationale**: joining stored forms is a copy and an upload of about 1 MB for a district; the slow part, working out the form, is done once per building.
- **To be settled by the trial**: the time to put a district together, and the pictures while the camera flies at full speed.

### R8. Shadows without shortcuts

- **Decision**: shadows are drawn every picture from the same buildings, at the level the camera gives them. The far cascades then hold mostly simple buildings.
- **Rationale**: this is what the test measured. No cache, so no stutter and no lag. The engine needs no change.

### R9. The viaduct

- **Decision**: its cells of 100 m get a second set of batches for far views, in which a span is a plain beam of the same outline and colours, 12 triangles instead of 578. Rails, piers and stations keep their models. The switch uses the distances and the margin of R1.
- **Rationale**: 12 million of 39 million triangles go. The beam keeps the width of the line, which is what is seen from afar.
- **Alternative**: the levels the engine makes on its own. They are on already and leave this model nearly whole.

### R10. No change to NEE

- **Decision**: everything above uses what NEE offers at `1538ec6`. If the trial shows otherwise, that is a pull request of its own, for the user to merge.

### R11. No tile for a wall

- **Decision**: a building with a wall that has no tile, or a game without readable tiles, stays at the medium level at any distance. The log says which kind of wall is missing.
- **Rationale**: correct to look at, only slower. A test over all styles makes sure it does not happen with the shipped tiles.
