# Contract: Robot Assets

Everything under `assets/robots/`, written by `scripts/pack_robot_parts.py` and `scripts/make_robot_clips.py`, read by `app/RobotAssets.cpp`. Little-endian. The game refuses a file with another version.

## `catalogue.json`

- `version`
- `joints`: the 158 joint names in the order every part uses
- `parts`: name, file, fits by name, picture files, and `emissiveStrength` for a part that glows. A material of one colour is a patch in the part's pictures, not a number. A part that no design and no outfit uses is left out
- `outfits`: style, suit, and `parts`, the list of `{"part": name, "fit": name}` it is drawn with, including the body pieces that stay visible
- `designs`: which parts belong to each body part design of the simulation, as `{"design name": ["part name"]}`

## `<part>.mpart`

| Block | Content |
| --- | --- |
| Header | magic `MPRT`, version, number of vertices, indices, fits, levels |
| Levels | first index and count for each of 6 levels; count 0 for a level the part does not have |
| Shared | for each vertex: texture coordinates in the packed picture, 4 joints, 4 weights; then the indices |
| Fits | for each fit: position, normal and tangent of every vertex |

Metres, Y up, facing +Z, feet at 0: as in the glTF export.

A part with no geometry at a level is not drawn there. Very small parts have no level 5.

## `<part>_BaseColor.jpg`, `_Normal.jpg`, `_ORM.jpg`, `_Emissive.jpg`

Six levels in one picture, level 0 largest, each with a border of its own colours. `ORM`: occlusion, roughness, metal. A missing file means the number in the catalogue is used.

`half/` holds the same pictures at half size; these are the ones always loaded.

## `clips.glb`

The skeleton with the 158 joints, a stand-in body with weight on every one of them (NEE drops a joint no vertex uses), and the clips `Walk`, `Stand`, `Sit`, `Lie`, `StairsUp`, `StairsDown`, in this order. The last two are two steps of 0.18 by 0.28 m, the left foot on the step the clip begins at. `Walk` stays in place; its stride in metres is `walkStride` in the catalogue, which `make_robot_clips.py` adds, so it runs after `pack_robot_parts.py`. `Lie` is one held pose on the floor with the skirt bones following the hips; `Sit` puts the hips on a seat 0.45 m high above the origin.

## `CREDITS.md`

Names the two Universal Animation Libraries by Quaternius, CC0 1.0, with their addresses and what was changed. States that no Mixamo clip is included.

## Checks (`RobotAssetsTests`)

1. Every design and outfit of the simulation's tables is in the catalogue, and the other way round.
2. Every file named exists, has the right version, and its indices and joints are in range; weights add up to 1.
3. Every outfit's fits exist.
4. No clip name or file comes from `export/Animations`.
