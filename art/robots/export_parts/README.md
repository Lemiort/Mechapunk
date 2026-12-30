# Robot parts

Made on 2026-12-25 from `robot_rigged.blend`, which is only read, never changed. `Parts/` is made by the scripts and not in git; the courier jacket and backpack (2026-12-30) are two parts more than the numbers below say.

- `Parts/<part>/<part>.gltf`: one garment or piece of the body, with its textures as separate files. 107 parts: 43 garments and 64 body pieces.
- Inside, meshes are named `<part>__<fit>_LOD0` to `_LOD5`. A fit is the shape for one body and for what is worn over it, for example `Corset__Heavy_underNeonBomberJacket_LOD2`. All fits of a part share one set of textures for each level. Very small parts have no LOD5.
- All parts use the skeleton of the finished characters, so any animation plays on them.
- `Parts/parts.json`: every part with its fits, and for each of the 64 characters the parts and fits it is made of, its metal and its cloth colours. It also lists body pieces that the clothes cover completely.

The textures have the model's own colours and the Steel metal. The colours of the 64 characters are only listed in `parts.json`.

## Make them again

    blender -b ../robot_rigged.blend --python scripts/plan_parts.py -- <full path>/Parts/parts.json
    blender -b ../robot_rigged.blend --python scripts/export_worker.py -- <full path>/Parts all

Start the second command several times at once to share the work; six took about 22 minutes. Instead of `all`, name parts, separated by commas. Finished parts are skipped: to make one again, delete its folder and `Parts/_temp/lock/<part>`.
