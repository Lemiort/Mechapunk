# Research: Animated Robots

Checked on 2026-12-24 and 25 by reading the code of the game and of NEE `1538ec6`, and by opening the exported parts and the animation packs. Nothing here has been run with the parts in the engine; the trial (R1) does that first.

## Facts

| Level | Meant for a robot this tall on screen | Triangles of a dressed robot, average |
| --- | --- | --- |
| 0 | 870 pixels | 39,200 |
| 1 | 400 pixels | 14,900 |
| 2 | 175 pixels | 6,600 |
| 3 | 80 pixels | 2,800 |
| 4 | 50 pixels | 1,100 |
| 5 | 14 pixels | 600 |

- In a 1080p window a watched robot is usually about 150 pixels tall, robots in a street 30 to 50, in the city view about 14, and about 590 at the closest zoom.
- Parts: 107 in 290 fits, 43 garments and 64 body pieces, about 150 MB packed. The 64 finished characters use 248 of the fits, 185 of them garments. A robot is about 18 parts. Seven robots put together from parts match the finished ones in shape; the other 57 were not compared.
- Every part has the same 158 joints: 65 of the body, the rest pistons and skirt bones.
- Each level of a part has its own pictures and its own texture coordinates, so a level cannot borrow another level's picture.
- All pictures at once, uncompressed: up to 1.4 GB of graphics memory, about three quarters of it level 0.
- Drawn today: every walking robot outdoors, riders and drivers, and the robots on the open floor. Robots inside closed buildings are not drawn.
- `World.hpp` is at 34,901 bytes, about 9,970 of its 10,000 tokens: it cannot grow.
- The download of version 0.2.0 is 54 MB.

## R1. The first step is a trial

- **Decision**: before any other work, draw 10,000 robots made of about 18 parts with a small tool that opens no visible window, beside the same crowd of box figures, and compare the times and a picture. Parts of a few outfits are enough, repeated under different names until there are 250 crowds.
- **Rationale**: NEE's million mannequins were one model. Here there are about 250 crowds, each culled and drawn once for the camera and once for each of the 4 shadow cascades: about 1,250 rounds a frame. This cost is on the processor and is not known.
- **Stop rule**: if the parts take longer than the box figures, the far levels (4 and 5) of each robot's look are merged into one model while loading, and the trial is repeated before going on.
- **Alternatives**: building everything first and measuring at the end, as a bad result would then change the data format.

## R2. One level for each robot, without changing NEE

- **Decision**: all parts share one `BakedClips`, built with a stand-in mesh as large as a dressed robot, and all have the same level errors.
- **Rationale**: NEE picks a crowd instance's level from the bounding sphere of the crowd's clips and from the mesh's level errors. With both the same for every part, every part of a robot gets the same answer, in the camera view and in the shadows. The sphere's centre is the middle of the body, which is what "measured from the chest" asks for.
- The error for a level is the robot's height divided by the height in pixels at which it takes over: 590, 265, 118, 63 and 26 pixels, halfway (by ratio) between the heights the levels were made for.
- **Alternatives**: the game picks the level and keeps a crowd for each level (six times as many crowds); a crowd of composed robots in NEE (a large engine change).

## R3. Small parts and dots

- **Decision**: the game leaves parts out by the robot's height on screen, before filling the crowds: small ones (ears, jaw, brooch, tie, belts) below 40 pixels, hands and other accessories below 20, everything but the chest below 5. Exact numbers are set in the trial.
- **Rationale**: NEE turns an instance under 4 pixels into a dot. If only the chest is submitted there, there is exactly one dot. This needs no engine change; the earlier note that it would was wrong.
- **Alternatives**: a "no dots" switch for each crowd in NEE.

## R4. One picture set for each part

- **Decision**: a packing script puts the six levels' pictures of a part into one picture beside each other and moves the texture coordinates to match. Pictures of one single colour become a number in the material.
- **Rationale**: a material for each level would mean six draws for each crowd and pass instead of one. It also turns about 2,000 picture files into about 300.
- **Risk**: colours can bleed between neighbours in the small levels; each picture gets a border, and the trial looks for it.

## R5. Graphics memory

- **Decision**: load every part's pictures at half size, and the full size only for parts of robots taller than about 300 pixels, letting it go again when unused, within a budget of 224 MiB.
- **Rationale**: the packed pictures at half size take roughly a quarter of 1.4 GB plus the packing's waste, about 0.4 GB. Few robots are ever that close. `TextureCache` already loads in the background and releases what is unused.
- **Alternatives**: compressed textures (NEE does not support them, and they would make the download larger than the JPEGs); leaving out level 0 (the user wants it).

## R6. A file format of the game's own

- **Decision**: the packing script writes one binary file for each part ([contracts/robot-assets.md](./contracts/robot-assets.md)); the game fills NEE's `ModelData` from it.
- **Rationale**: NEE's loader joins all meshes of a file and numbers joints for each file separately, so fits, levels and a shared skeleton would have to be taken apart again in the game. Fits of a part share triangles, texture coordinates and joint weights, which are stored once. Loading becomes one read instead of an import.
- **Alternatives**: glTF read by NEE (above); 1,700 small glTF files.

## R7. Movements

- **Decision**: four clips from Quaternius' two Universal Animation Libraries, Standard, both CC0 1.0 by the licence in the download: `Walk_Loop`, `Idle_Loop`, `Sitting_Idle_Loop` (library 1), and the first frame of `LayToIdle` (library 2) held as lying. A script moves them onto the robots' skeleton in Blender and bakes the pistons and skirt bones with the model's own scripts.
- **Rationale**: the clips were found by opening both downloads. None of the Mixamo clips is needed.
- **Risk**: the packs use other skeletons, so shoulders, feet and skirts while sitting have to be looked at. If a clip cannot be made to fit, that pose is made by hand in Blender.
- **Result (trial, 2026-12-25)**: the four clips fit without hand-made poses. The skirt bones are simulated once a clip, for the qipao, and every skirt and coat shares them; `Lie` leaves them on the hips. R2's heights and R3's limits stay as written.
- Joints keep their names from the Mixamo rig (`mixamorig:...`). These are names, not animation.

## R8. Time in a clip

- **Decision**: the crowd's own clock stays at 0 and every robot carries its time in the clip. Walking: distance walked divided by the clip's stride. Standing and sitting: real seconds, stopped while paused, plus an offset from the robot's id. When a robot would pass more than a quarter of a stride in one picture, its legs move at a steady normal pace instead. Each picture's part of a round is added to the robot's own count, so a change between the two does not make the legs jump.
- **Rationale**: feet then follow the ground at every speed, a paused city holds still, and fast-forward does not flicker.

## R9. The selected robot

- **Decision**: draw it in crowds of its own, made when first needed, with copies of its materials lit all over in the highlight colour and 1.2 times as large, as today.
- **Rationale**: crowds have no colour for each instance. Single meshes could play the same clips, but NEE would pick a level for each part by the part's own bounds; crowds give all parts one level.
- **Changed on 2026-12-26**: at the user's wish the selected robot is marked by an outline only (REQ-282). It is drawn with the others; its own crowds are drawn once more into a depth mask, and a white line goes round it.

## R10. Clear clothes

- **Decision**: new robots do not get the clear raincoat's suit until the engine can draw see-through crowds. Visors are drawn opaque.
- **Rationale**: an opaque raincoat would hide the body behind a pale shape, which the spec rules out. The parts stay in the data.

## R11. Items

- **Decision**: two new kinds, `BodyPart` and `Garment`; a new material, `Fabric`; a new field, the design; a new place, `Worn`, with `where` naming the robot.
- Body part items: face, jaw, ears, torso (with hips and the inner head), arms, left hand, right hand, legs, and hair, which is optional: 8 or 9 for each robot, and 3 to 7 garments, 8 for the Detective suit.
- **Condition**: the existing `Body` keeps the condition of head, torso, hands and legs. An item's own condition stays at full while it is fitted and nothing reads it.
- **Where the rules live**: the designs and sets are a table in the simulation (`Wardrobe`), because the headless runner has no assets. A test compares it with the packed parts.
- **Alternatives**: a separate list on the robot (would have to become items later); reading the sets from a file (the simulation would depend on assets).

## R12. Choosing looks without changing the city

- **Decision**: each robot's look is drawn from its own generator, `Pcg32::FromSeed(seed, kOutfitStream + robot id)`, for new cities and newcomers alike. New cities dress their robots after everything else, newcomers after their plates and cups.
- **Rationale**: no existing draw moves, and a robot's look does not depend on who arrived before it. Gangs already use a generator for each index at run time in the same way.
- **Consequence**: later newcomers' plates and cups get other item numbers than before, as they share the counter. Nothing reads those numbers. The comparison of saves therefore leaves all items out.

## R13. Fits

- **Decision**: a table lists the outfits that can be worn: body and garments together, each with its fits and the body pieces it leaves visible. The view looks the robot's items up in it.
- **Rationale**: these combinations are the ones exported and known to fit. A set of clothes that is not in the table is refused by validation.
- Hair and hats: suits with a hat or hood that hides the hair come without hair, as the finished characters do.

## R14. Assets in the repository

- **Decision**: commit the packed parts under `assets/robots/` as normal files, once, after the trial has settled the format.
- **Rationale**: anyone must be able to build from the repository (FR-027). No file comes near GitHub's 100 MB limit. The repository, 100 MB today, grows for good by the size of every version committed, so the parts should not be committed repeatedly.
- **Alternatives**: Git LFS (quota on a public repository); a separate download (breaks building from source alone).
