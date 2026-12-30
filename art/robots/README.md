# Robots: how they are made and how to make them again

Written 2026-12-23 for Blender 5.3.1; moved into the game's repository on 2026-12-30.

`robot_rigged.blend` (200 MB) is in Git LFS: if a clone has a small text file in its place, run `git lfs pull`. Every version pushed takes its full size of the LFS storage, so commit it when a change is finished, not at every save. **`source/clips/` is not in git** (Mixamo, may not be published) and exists only on the developer's disk; the exports need it.

| Item | What it is |
|---|---|
| `robot_rigged.blend` | **The master model.** All body parts, clothes, materials, skeleton and levels of detail. |
| `export/` | The 64 finished characters, 4 shared animations, `characters.json` and a preview picture. The game does not use them, and they were not moved here. |
| `export_parts/` | Scripts that make the single parts the game does use, and how to run them. |
| `source/export/` | Scripts that make `export/` from the master model. |
| `source/build/` | Scripts that build the master model itself from nothing. |
| `source/clips/` | The sample animation clips the exports use. See the licence note below. |
| `source/robot_facts.json` | Every part, garment, slot, material and bone name, read from the master model. |

## Make the exports again

    cd source/export
    python export_all.py                  all 64, into export_new/
    python export_all.py --only 16,62     just these numbers

- Needs Python 3, Blender 5.3 and an NVIDIA RTX card (textures are baked with Cycles on OptiX; to use something else, change `setup_cycles` in `explib.py`). If Blender is not in the Steam folder, add `--blender "path/to/blender.exe"`.
- About 2 minutes per character per process. `--processes 6` is the default.
- It writes to `export_new/`, never over `export/`. Finished files are skipped, so an interrupted run can be started again. **Delete a character's file to make it again.**
- It ends with a check of every file (names, skeleton, heights, order of the levels). "errors 0" is what you want.
- `export_new/_temp` holds logs, loose textures and preview pictures and can be deleted.

## Add or change a character

Edit `source/export/characters_list.py`:
- `LOOKS`: the 15 casual outfits, each a list of garment names from the table below.
- The loop under it gives each of the 4 bodies all 15 outfits and picks face, jaw, hair, ears and metal by a fixed rule, so the result is the same every time.
- The four `CH.append(...)` lines are the specials (Detective, Diva, two qipao looks). Copy one to add your own.
- `tint` changes fabric colours, `parts` gives single parts another metal.
- The `assert` near the end expects exactly 64 different characters. Change the number if you add some.
- Keep `Robot_64_Light_Qipao`: the shared cloth movement in the animations is simulated on it.

## Build the master model again

    cd source/build
    python rebuild_model.py               about 11 minutes, saves robot_rebuilt.blend
    python rebuild_model.py --drape       also simulates the cloth again

Checked on 2026-12-23: the rebuilt model has the same skeleton, and 201 of 202 parts are identical to the master (one hidden shape of the hoodie, worn under the trench coat, differs at a few points). `--drape` was only tried on one garment, which came out within 6 mm of the stored result, so look the clothes over after a full run.

**The scripts know nothing about changes made by hand in `robot_rigged.blend`.** For small changes edit the .blend; for changes to the design edit the scripts and rebuild. After changing a body or the shape of a soft garment, use `--drape`; otherwise the stored results in `work/drape` are used.

| Script | Makes |
|---|---|
| `kit3.py` | modelling tools (panels, tubes, pistons, turned shapes) |
| `robot_body.py` | skeleton, bodies, heads, hair, metals, colour schemes, moods, studio light |
| `fem_body.py`, `diva_body.py` | Feminine and Diva parts |
| `robot_clothes.py` | clothing engine; `clothes_sets.py`, `clothes_new.py`, `diva_clothes.py` hold the garments |
| `clothes_link.py`, `diva_install.py` | join clothes, slots and body fits to the robot |
| `swing_setup.py`, `swing_bake.py` | cloth bones and their movement |
| `lods.py` | levels of detail |
| `robot_wardrobe.py` | the **Robot** tab in Blender (also stored inside the .blend) |
| `work/drape.py`, `work/bgfit.py` | cloth simulation, and fitting the layers to every body |

## The courier uniform

`source/build/clothes_courier.py` makes the jacket and the backpack (2026-12-30). To change them, edit it and run

    cd source/build
    python make_courier.py                about a minute, saves robot_with_courier.blend

It takes the model, replaces the two garments in a copy and leaves the model alone. Look at the copy, then put it in the model's place. `rebuild_model.py` does not make them: after a rebuild, run `make_courier.py --model <the rebuilt model>`.

## Into the game

1. Export the parts: `export_parts/README.md`.
2. `python scripts/pack_robot_parts.py <Parts folder> <empty folder>` in the repository's root, with `--parts A,B` for single ones.
3. Copy the files into `assets/robots/` and put the new entries into its `catalogue.json`. The four `CourierUniform` outfits were added by hand and `walkStride` comes from `scripts/make_robot_clips.py`: keep them.

## Skeleton

- 234 bones in `MP_Rig`: `root`, 65 standard `mixamorig:` bones, 60 cloth bones `SWG_<angle>_<1-5>`, and helpers for pistons (48) and cloth (60).
- The exported skeleton has only the 158 bones that move something. All characters share it.
- Rest pose is a T-pose, height 1.80 m, 30 frames per second.
- Mixamo characters do not all use the same bone directions. Always bring clips in with `mixamo_import.py` (inside the .blend); do not copy keyframes.
- Every rigid part follows one bone. A new part needs an Armature modifier and a vertex group named after its bone.

## Controls on `MP_Rig` (Object Properties > Custom Properties, or the Robot tab, key N)

| Property | Values |
|---|---|
| `torso` | 0 Standard, 1 Heavy, 2 Light, 3 Feminine |
| `shoulders` | 0 Standard, 1 Heavy, 2 Light, 3 Diva, 4 Feminine |
| `arms` | 0 Standard, 1 Heavy, 2 Light, 3 Diva, 4 Feminine |
| `hips` | 0 Standard, 1 Heavy, 2 Light, 3 Feminine |
| `legs` | 0 Standard, 1 Heavy, 2 Light, 3 Diva, 4 Feminine |
| `face` | 0 Calm, 1 Raider, 2 Lens, 3 Diva |
| `jaw` | 0 Grille, 1 Tusk, 2 Guard, 3 Lips |
| `hair` | 0 None, 1 Slick, 2 Cables, 3 Panels, 4 Waves |
| `ears` | 0 Round, 1 Blade |
| `scheme` | 0 Steel, 1 Copper, 2 Blackened, 3 Gold, 4 Cobalt, 5 Crimson, 6 Hazard, 7 Olive, 8 Rose bronze |
| `mood` | 0 Calm, 1 Happy, 2 Curious, 3 Sad, 4 Scared, 5 Angry, 6 Asleep |
| `voice` | 0 to 1, light in the jaw while talking |

- Full bodies as used in `characters_list.py` (torso, shoulders, arms, hips, legs): `AAAAA` Standard, `BBBBB` Heavy, `CCCCC` Light, `CDDCD` Diva, `FFFFF` Feminine.
- `part_scheme` on a single part: 0 follows the robot, 1 to 9 is a metal of its own (scheme number + 1).
- If the Robot tab is missing, open `robot_wardrobe.py` in Blender's Text Editor and press Run Script.

## Clothes

A garment takes none, one or several of 12 slots: head, eyes, face, neck, under, top, waist, outer, gloves, bottom, legs, feet. Putting one on removes what shares a slot with it. "Hides body" means the robot parts it covers are not drawn (`replaces_body` on the garment). Shape keys fit it to each body and under outer layers.

| Garment | Slots | Covers | Hides body | Triangles |
|---|---|---|---|---|
| Cat-ear headset | head | – | no | 4,528 |
| Chest harness | none | – | no | 5,476 |
| Clear raincoat | outer | – | no | 76,172 |
| Corset | waist | waist | no | 23,284 |
| Detective belt | waist | – | no | 2,036 |
| Detective fedora | head | hair | yes | 3,790 |
| Detective shirt | under | chest, waist, shoulders, upperarms | yes | 50,944 |
| Detective shoes | feet | feet | yes | 31,688 |
| Detective tie | neck | – | no | 1,660 |
| Detective trench coat | outer | shoulders, upperarms | yes | 83,832 |
| Detective trousers | bottom | pelvis, thighs, knees, shins | yes | 50,788 |
| Detective waistcoat | top | waist | yes | 30,188 |
| Diva bodice | top | chest | no | 34,572 |
| Diva brooch | none | – | no | 3,752 |
| Diva feather pin | head | – | no | 3,648 |
| Diva heels | feet | feet | yes | 19,224 |
| Diva petal overskirt | waist | – | no | 96,824 |
| Diva pleated skirt | bottom | pelvis | no | 44,788 |
| Evening gown | under, top, bottom | pelvis | no | 87,472 |
| Fishnet stockings | legs | knees, shins | no | 39,856 |
| Glow choker | neck | – | no | 2,376 |
| Halter crop top | under | chest | no | 18,520 |
| LED mask | face | – | no | 6,344 |
| Monk cowl | neck | shoulders | yes | 21,056 |
| Monk rope belt | waist | – | no | 5,964 |
| Monk skirt | bottom | pelvis, thighs, knees | yes | 49,600 |
| Monk wrap | top | chest, waist | yes | 31,496 |
| Neon bomber jacket | outer | shoulders, upperarms, forearms | yes | 72,132 |
| Neon kasa hat | head | hair | yes | 9,024 |
| Neon qipao | top, neck, bottom | chest, waist, pelvis | yes | 65,612 |
| Neon visor | eyes | – | no | 2,864 |
| Netrunner bodysuit | under, legs | chest, waist, shoulders, upperarms, forearms, pelvis, thighs, knees, shins | yes | 98,428 |
| Opera gloves | gloves | forearms | yes | 27,144 |
| Platform boots | feet | feet | yes | 69,680 |
| Pleated mini skirt | bottom | pelvis | no | 34,952 |
| Street beanie | head | hair | yes | 4,234 |
| Street hoodie | top | chest, waist, shoulders, upperarms, forearms | yes | 69,600 |
| Street joggers | bottom | pelvis, thighs, knees, shins | yes | 71,412 |
| Street sneakers | feet | feet | yes | 40,216 |
| Techwear trousers | bottom | pelvis, thighs, knees, shins | yes | 67,764 |
| Thigh holster | none | – | no | 4,252 |
| Thigh-high stockings | legs | knees, shins | yes | 46,528 |
| Utility belt | waist | – | no | 5,280 |

Outfits stored in the model:
- **Detective:** Detective shirt, Detective tie, Detective waistcoat, Detective trousers, Detective belt, Detective shoes, Detective trench coat, Detective fedora
- **Street:** Street hoodie, Street joggers, Street sneakers, Street beanie
- **Monk:** Monk wrap, Monk cowl, Monk skirt, Monk rope belt
- **Neon qipao:** Neon qipao, Opera gloves, Thigh-high stockings, Platform boots
- **Arcade:** Halter crop top, Pleated mini skirt, Thigh-high stockings, Platform boots, Glow choker, Cat-ear headset, Opera gloves
- **Gala:** Evening gown, Opera gloves, Glow choker
- **Netrunner:** Netrunner bodysuit, Neon bomber jacket, Utility belt, Platform boots, Neon visor
- **Rain runner:** Halter crop top, Techwear trousers, Clear raincoat, Chest harness, Platform boots, LED mask, Neon kasa hat
- **Corset punk:** Detective shirt, Corset, Pleated mini skirt, Fishnet stockings, Platform boots, Thigh holster, Glow choker
- **Diva:** Diva bodice, Diva petal overskirt, Diva pleated skirt, Diva brooch, Diva heels, Diva feather pin

## Proportions

The Feminine body follows the ANSUR II body survey (women and men of the same height): shoulders 6-8% narrower, chest 1-3% narrower, hips 9-10% wider.

| Width at 1.80 m | Standard | Feminine |
|---|---|---|
| Chest | 316 mm | 302 mm |
| Hips | 335 mm | 368 mm |
| Shoulders, arms down | 538 mm | 495 mm |

The thin waist is a style choice.

## Levels of detail and textures

| Level | Robot height on screen | Average triangles | Texture |
|---|---|---|---|
| LOD0 | 870 px | 39,200 | 2048 |
| LOD1 | 400 px | 14,900 | 1024 |
| LOD2 | 175 px | 6,600 | 512 |
| LOD3 | 80 px | 2,800 | 256 |
| LOD4 | 50 px | 1,100 | 128 |
| LOD5 | 14 px | 600 | 64 |

In Mechapunk (1080p window) one watched robot is about 150 px tall, a street view 30-50 px, the city view 14 px.

- Each `.glb` has one skeleton and the meshes `<name>_LOD0` to `<name>_LOD5`. Units are metres, Y up, facing +Z.
- The body material `<name>_LODn` has base colour, ORM (occlusion, roughness, metallic), normal and emissive textures inside the file. Occlusion is baked for LOD0-LOD2 only.
- `Eyes` and `Voice` are separate materials, so the game can set mood colour and speech light. Clear plastic and visor glass are also separate and need transparency.
- Mood colours (linear RGB): Calm 0, .75, .62; Happy 1, .50, .01; Curious .16, 1, .02; Sad .01, .07, 1; Scared .42, .02, 1; Angry 1, .012, .008; Asleep off.
- `Idle`, `Walk` and `Run` loop, `Dance` does not. Any clip plays on any character.

## What NEE still needs

Skeletons and animation from glTF, textures stored inside the file, skinning on the graphics card for crowds, a level of detail for each robot by its height on screen, and mood and voice colour per robot. Not started.

## Things learned the hard way

- **One set of animations is enough.** Cloth movement simulated on the qipao works for all garments, so there are 4 clips, not one set per character.
- **Hidden surfaces:** test with long rays (1.5 m). Short ones think the inside of a hollow coat is open and leave dark patches in the bake.
- **Knees through skirts:** more room around the legs was not enough; thighs hidden by a skirt are also made slimmer on export (`slim.py`).
- **Metal looks like ceramic** if metallic is between 0 and 1. Keep it at 1 and show dirt with roughness.
- **Shape keys block Decimate.** `lods.py` simplifies the base shape and carries the body fits over.

## Known flaws

- A leg can show through a short skirt for a moment when running.
- Small dark marks on some clothes on the simpler levels, seen up close.
- Fishnets are exported as plain stockings.
- The long Cables hair is stiff and cuts into collars, so the exports avoid it with heavy bodies and coats.

## Names and licences

- The trench-coat outfit is called **Detective**. All names start with `MP_`.
- `source/clips/` holds Mixamo animations from the public three.js examples (`Xbot.glb` and `Samba Dancing.fbx`). As far as we could confirm, Adobe allows them inside a finished game but not as separate files. **Keep `source/clips/` and `export/Animations/` out of public repositories**, and check Adobe's current terms before a release. This repository is public: the `.gitignore` beside this file leaves them out.
- To replace them, put other clips in with `mixamo_import.py`, or change `CLIPS` in `export_animations.py` and `clips()` in `wearlib.py`.
