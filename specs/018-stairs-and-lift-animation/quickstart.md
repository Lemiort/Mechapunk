# Quickstart: Robots Climb Stairs and Stand in Lifts

1. Build and run `ctest --test-dir build/build/Release -R "StairSteps|InteriorCut"`.
2. In the game select a robot that lives above the ground floor, press F, then J until it sets off. Low dormitories and malls have robots on the stairs, tall ones in the lift.
3. To make the clips again: `blender -b art/robots/robot_rigged.blend --python scripts/make_robot_clips.py -- art/robots <UAL1_Standard.glb> <UAL1_Standard_RM.glb> <UAL2_Standard.glb> assets/robots --stairs`.
