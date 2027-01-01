# Implementation Plan: Robots Climb Stairs and Stand in Lifts

**Branch**: `018-stairs-and-lift-animation` | **Date**: 2027-01-01 | **Spec**: [spec.md](spec.md)

## Summary

The points of a way say how many steps up a flight they are. On stairs a robot plays one of two new clips, and the time into it is that count, two steps a round. Without speed it stands.

## Technical Context

**Language/Version**: C++23; Python in Blender for the clips

**Storage**: none; the save version stays 103

**Testing**: GoogleTest (`tests/StairStepsTests.cpp`, `tests/InteriorCutTests.cpp`)

**Constraints**: NEE is not changed; every file under 10,000 tokens, every module under 25,000

## Constitution Check

- Determinism, money, saves: only the view changes. Pass.
- No teleporting: ways keep their ends; the half landing has its true height. Pass.
- Requirements registered: REQ-352, REQ-353. Pass.

## Decisions

- **The clips are made from the CC0 walk** (`scripts/robot_stair_clips.py`): its arms and back, with the legs solved for steps 18 cm high and 28 cm deep. No library here had a climb.
- **The step count tells the time into the clip**, not the distance covered: so a foot is on its step at every speed and on every stair.
- **`--stairs` adds the two clips to clips.glb** and leaves the others byte for byte: baking all anew moves the skirts a little.
- **The floor is 0.32 m over a storey's bottom**, slab and covering: robots used to stand 12 cm in it, and so in the steps.
- **A metro platform's stairs have steps of 20 cm**; there were 16 whatever the height.
