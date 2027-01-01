# Quickstart: Lifts and Props

1. `ctest --test-dir build/build/Release -R "Lifts|PlanWays|RouteWalks|ObjectDraws|CartonShelves"` passes.
2. In the game: open a dormitory of five floors or more, pick a robot that goes out, press F and watch it take the lift.
3. Open an arcade, a charging bay and a small shop in the evening.
4. Remake the models: `blender -b --factory-startup --python art/props/make_props.py -- --preview DIR`.
