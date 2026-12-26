# Data Model: Building Levels of Detail

All of this belongs to the view. Nothing is saved and nothing in the simulation changes.

## Level

`Full`, `Medium`, `Simple`.

| From | To | When (distance to the nearest point of the building's box) |
| --- | --- | --- |
| Full | Medium | over 110 m |
| Medium | Full | under 100 m |
| Medium | Simple | over 440 m, and the building has a simple form |
| Simple | Medium | under 400 m |

- A camera that jumps may go from Full to Simple or back in one step.
- A building drawn for the first time takes the level of its distance, without the margin.
- An open building and a building site have no level: they are drawn as today.
- The distances are constants of the view, settled by the trial.

## BuildingBatches (one for each finished building)

| Field | Meaning |
| --- | --- |
| building | its id |
| box | the building's box in the world, for the distance |
| always | batches of all pieces except the ones below |
| detail | batches of frames, trim and small clutter: Full only |
| level | as above |
| form | its SimpleForm, or none (R11) |
| district | the district its middle lies in |

## SimpleForm (plain data, no graphics card)

| Field | Meaning |
| --- | --- |
| walls | rectangles: corners, outward direction, tile, place in the window map, size in window cells |
| boxes | roofs, parapets, roof gear, walkways, open parking decks, slopes and struts: corners and material |
| lights | neon and signs: corners and glowing material |
| windows | the texels of its walls in the window map |
| loosePanes | glass without a tile: roof lights, and doors and windows of walkway sides: corners, lit or not, colour of the light; drawn as boxes |

Rules:

- Made from the same `KitPiece` list as the full building, and from the plan's blocks (`MassingOf`).
- Every pane of the building is in exactly one window cell or in `loosePanes`.
- A pane is lit in `windows` or `loosePanes` exactly when `WindowLit` says so.
- The same building gives the same form.

## Window map

- One texel for a window cell; its four bytes stand for up to four panes: 0 is dark, other values name the light's colour and strength.
- Beside it, for each pane, the dice of its room as `InteriorWindow.fsh` rolls them (8 bytes), so that the simple form shows the same curtains, furniture and light.
- Where a bay has more than four panes, each pane gets a cell of its own.
- A wall owns a rectangle of cells: across the wall, and one row for each floor.
- A demolished building gives its rectangles back.

## Tile

| Field | Meaning |
| --- | --- |
| kind | style, facade kit, home window, kind of block, shopfront or not, with windows or without: unique |
| place | its place in the tile picture |
| cells | window cells across and floors up, 1 to 4 each |
| fingerprint | of everything it was made from |

Files: [contracts/facade-tiles.md](./contracts/facade-tiles.md).

## District

| Field | Meaning |
| --- | --- |
| square | its place in the grid |
| simple | the buildings in it that are at the Simple level, in id order |
| meshes | one for each material, made from their forms |
| stale | whether the meshes must be made again, and whether that may wait (level only) or not (R7) |

## Metro cells

Each 200 m cell with track has its rails, a near and a far set of batches of its viaduct spans, and a level: far beyond 440 m, near again below 400 m. (Cells of 100 m would add hundreds of batches to the view of the whole city.)
