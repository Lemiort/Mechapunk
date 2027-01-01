# Surface textures

Scanned PBR texture sets from Poly Haven (https://polyhaven.com), CC0 (public
domain), at 1k: `<name>_diff.jpg` base colour (sRGB), `<name>_nor_gl.jpg` normal
map (OpenGL), `<name>_arm.jpg` occlusion, roughness, metal. Drawn as patterns
(app/Finish.hpp, shaders/Textured.fsh) under the game's own colours.

| File stem | Poly Haven asset | Meters per tile |
|---|---|---|
| asphalt | asphalt_02 | 3.00 |
| paving | concrete_pavers_02 | 2.00 |
| grass | sparse_grass | 2.00 |
| concrete | concrete_wall_008 | 2.71 |
| brick | brick_wall_02 | 2.00 |
| roof | gravel_concrete_02 | 2.10 |
| floor | laminate_floor_02 | 1.70 |
| fabric | poly_wool_herringbone | 0.28 |
| wood | teak_veneer | 1.00 |

The concrete `_diff` and `_arm` carry a large-scale mottle composited by
`scripts/make_concrete_mottle.py` over the pristine scan: the clean scan's only
features average away at city distances and its walls rendered one flat colour.
The script is rerunnable - it refetches the pristine scan when the local file
has already been mottled.

The `cardboard` set (0.50 m) is the game's own: `scripts/make_cardboard_textures.py`
draws it.

The wood `_diff` is the scan with its grain made stronger, so that it shows from
the game's camera: `scripts/make_wood_textures.py`, rerunnable.
