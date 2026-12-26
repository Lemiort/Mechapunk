# Contract: facade tiles

Between the bake tool, the game and the tests.

## Files, under `assets/textures/facades/`

| File | Content |
| --- | --- |
| `facades_base.png` | colour of wall and rooms by daylight, sRGB |
| `facades_normal.png` | direction of the surface, relative to the wall |
| `facades_surface.png` | red metallic, green roughness, blue the pane: 0 wall, 1 to 4 the pane in its window cell |
| `facades_panes.png` | 16 bits a channel: the pane in its cell with its kind of room and whether it is a hall; where across and up the pane the texel lies; the pane's width and height. The shader draws the room itself |
| `facades.json` | the catalogue |

- All pictures have the same size and layout. A window cell is 64 texels wide and high; tiles have a border that repeats their edge.
- Blue in `facades_surface.png` and all of `facades_panes.png` are never averaged or filtered.

## Catalogue

- `version`: of this format. The game refuses another one, logs it and draws no simple buildings.
- `tiles`: one entry for each kind of wall, sorted: `style`, `kit`, `window`, `room`, `block`, `walkway`, `x`, `y`, `cellsAcross`, `cellsUp`, `fingerprint`.

## The tool

`mechapunk-facade-bake.exe`, run in the build folder, opens no visible window.

| Call | Result |
| --- | --- |
| `--out <folder>` | bakes all tiles and writes all files; the same input on the same PC gives the same files |
| `--check` | works out the fingerprints only and names the tiles that are outdated; exit code 1 if there are any |

It covers every kind of wall that the 18 styles can produce with the sizes, seeds and rooms the game allows, and prints each kind it had to leave out, with the reason.

## Tests (no graphics card needed)

| Test | Fails when |
| --- | --- |
| `FacadeTiles.AreCurrent` | a fingerprint differs. The message names the tiles and the command to bake them |
| `FacadeTiles.CoverEveryStyle` | a building of any style, over a range of sizes and seeds, has a wall without a tile |
| `FacadeTiles.CatalogueIsSound` | entries repeat, overlap or lie outside the picture |

## When baking is needed

After a change to the building styles, the facade code, the colours of pieces, the room pictures or the window shader. The new pictures are looked at before they are committed.
