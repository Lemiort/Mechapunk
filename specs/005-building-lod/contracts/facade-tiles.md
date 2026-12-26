# Contract: facade tiles

Between the bake tool, the game and the tests.

## Files, under `assets/textures/facades/`

| File | Content |
| --- | --- |
| `facades_base.png` | colour of the wall, sRGB. Under glass: the wall's average, so that far walls keep their colour |
| `facades_surface.png` | red and green the direction of the surface relative to the wall, blue metallic, alpha roughness |
| `facades_panes.png` | twice as wide; two texels hold four 16-bit numbers: the pane in its window cell (0 is wall) and whether it is a hall; where across and up the pane the texel lies; the pane's width by its height. The shader draws the room itself |
| `facades.json` | the catalogue |

- A tile is 256 by 256 texels, 8 tiles to a row, counted from the lower left. The game loads each as a layer of an array texture, so tiles need no border.
- `facades_panes.png` is never averaged or filtered.

## Catalogue

- `version`: of this format. The game refuses another one, logs it and draws no simple buildings.
- `tiles`: one entry for each kind of wall, sorted: `name`, `style`, `kit`, `window`, `block`, `shopfront`, `glazed`, `x`, `y` (lower left texel), `cellsAcross`, `cellsUp`, `fingerprint`.

## The tool

`mechapunk-facade-bake.exe`, run in the build folder, opens no visible window.

| Call | Result |
| --- | --- |
| `--out <folder>` | bakes all tiles and writes all files; the same input on the same PC gives the same files |
| `--check` | works out the fingerprints only and names the tiles that are outdated; exit code 1 if there are any |

It covers every kind of wall that the 18 styles can produce with the sizes, seeds and rooms the game allows, and prints every tile with its share of glass. The room behind a window is no part of the kind: the shader draws it. Walkway sides and open parking decks have no tile: their pieces are drawn.

## Tests (no graphics card needed)

| Test | Fails when |
| --- | --- |
| `FacadeTiles.AreCurrent` | a fingerprint differs. The message names the tiles and the command to bake them |
| `FacadeTiles.CoverEveryStyle` | a building of any style, over a range of sizes and seeds, has a wall without a tile |
| `FacadeTiles.CatalogueIsSound` | entries repeat, overlap or lie outside the picture |

## When baking is needed

After a change to the building styles, the facade code, the colours of pieces, the ornament models or the window shader. The room pictures and the brick and concrete patterns are not in the fingerprint: bake by hand after changing the patterns. The new pictures are looked at before they are committed.
