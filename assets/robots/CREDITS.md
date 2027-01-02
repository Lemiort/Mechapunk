# Robot assets: credits

The body parts, garments and their pictures come from this project's own
robot model, packed by `scripts/pack_robot_parts.py`.

## Movements

The movements in `clips.glb` come from two libraries by Quaternius, both
CC0 1.0 (public domain dedication,
https://creativecommons.org/publicdomain/zero/1.0/):

- Universal Animation Library,
  https://quaternius.com/packs/universalanimationlibrary.html
- Universal Animation Library 2,
  https://quaternius.com/packs/universalanimationlibrary2.html

Changed by `scripts/make_robot_clips.py`: retargeted to the robot's skeleton,
cut to `Walk`, `Stand`, `Sit`, `Lie`, `Talk`, `SitTalk`, `Nod`, `Shake`,
`Use`, `Reach`, `Fix`, `Dance`, `Fold` and `Phone` (the gestures eased into the
resting pose at both ends; `Type` and `Drink` are made from `Sit`, `Play` and
`Look` from `Stand` by `scripts/robot_work_clips.py`), and the skirt and coat bones baked
for all but `Lie`.

`StairsUp` and `StairsDown` are made from `Walk` by
`scripts/robot_stair_clips.py`: its arms and back, with the legs set on steps.

No Mixamo clip is included. The skeleton's bone names follow Mixamo's naming.
