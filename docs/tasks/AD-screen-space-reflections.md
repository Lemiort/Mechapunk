# AD. Screen-space reflections: wet streets and glass mirror the city

Status: AD0 to AD3 done 2026-12-19; user to check in the game with the
City panel's "Force rain" aid: while it rains the streets, walls and
grounds mirror the city, glass and metal reflect always, and wet
surfaces reflect more than dry ones. Build and ctest (487) pass. Save
version unchanged: 83.

The user asked for the fresh NEE - async loading, screen-space
reflections, the shadow crossfade - and for its reflections to show on
the city: wet ground and exteriors reflect, metals and windows always
reflect, and wet surfaces reflect more. NEE's SSR plan (PR #91) lists the
downstream work: glass at low roughness to enter the gate, the rain
roughness drop already feeding the G-buffer, optionally ripple normals.

Engine state: NEE origin/master 7967ec5 - async loading (PR #90),
screen-space reflections (PR #91), shadow crossfade (PR #92). SSR is
deferred-only and the city draws deferred; `ScreenSpaceReflectionSettings`
opts in per scene, the march falls back to the analytic sky, and the
roughness gate (full weight at 0.45, none at 0.75) keeps matte surfaces
out.

Finishes (`GameRenderer.cpp` `ValuesOf`): Matte 0.85, Satin 0.5, Gloss
0.22, Metal 1.0/0.3, Lacquer 0.12. `CityStatic` gives glass parts Gloss;
rails, wheels and poles are Metal. Glass and metal pass the gate with no
material work; only the wet drop needed lifting for walls.

### - [x] AD0. The engine bump to master 7967ec5 (external)
**Depends on:** nothing. **Save change:** no.
**Open:** `external/NEE`.
**Do:** point the submodule at origin/master (7967ec5): async loading,
screen-space reflections and the shadow crossfade merge. The engine's
shaders arrive with the checkout; the build re-copies them.
**Tests:** none - the engine's own suite runs in its repository.
**Check:** build, ctest.

### - [x] AD1. SSR on in the city renderer (rendering) [REQ-202] [REQ-204]
**Depends on:** AD0. **Save change:** no.
**Open:** `app/GameRenderer.hpp`, `app/GameRenderer.cpp`.
**Do:**
1. Load `shaders/fullscreen.vsh` with `DSScreenSpaceReflections.fsh` (the
   march) and `DSAddToLight.fsh` (the fold) into the deferred pipeline's
   resources.
2. Enable `ScreenSpaceReflectionSettings` at city scale: the march
   reaches the street-to-tower span (80 m, 128 steps, step scale 4); the
   roughness gate keeps the engine defaults.
**Tests:** none - window code; the build is the check.
**Check:** build, ctest; the user looks in the game.

### - [x] AD2. Wet walls enter the reflection gate (rendering) [REQ-205]
**Depends on:** AD1. **Save change:** no.
**Open:** `assets/shaders/Plain.fsh`, `assets/shaders/Textured.fsh`.
**Do:**
1. Split the rain term in two: the soak that darkens keeps its quarter on
   walls, and a new water film (0.55 on walls, 1.0 sky-facing) drops
   roughness toward 0.2. A wet wall lands near 0.49 roughness - inside
   the gate at ~86% weight - while dry stays matte.
**Tests:** none - shader code; the build is the check.
**Check:** build, ctest; the user looks in the game while it rains.

### - [x] AD3. The wet look reads at the city's usual rain (rendering) [REQ-203] [REQ-206]
**Depends on:** AD1. **Save change:** no.
**Open:** `assets/shaders/Plain.fsh`, `assets/shaders/Textured.fsh`, `app/GamePanels.cpp` (the City panel; then `app/main.cpp`).
**Do:**
1. The first tuning gave walls a 0.55 share of the water film, which at
   the weather's usual rain left walls at the gate's edge and streets
   faint - the user saw no wet at all. The film now spares no outdoor
   face (rain drives onto walls too) and the soak darkens a third on
   sky-facing surfaces, a quarter of that on walls. A drizzle stays near
   matte, a usual rain (40 of 100) reflects at half weight, a heavy
   spell fully.
2. A "Force rain" test aid in the City panel: a checkbox with a slider
   (10-100, heavy rain at 80) overriding the weather's rain, so the wet
   look can be checked without waiting for a spell. The weather cycled
   dry 8-48 hours and rains 1-8 then, light rain the more common (its
   heaviness is squared); at x1 speed a game hour takes two real
   minutes, so dry spells outlast a sitting. (Task AE has made it
   rainier since: dry 4-24 hours, rain 1-10, every spell real rain.)
**Tests:** none - shader and window code; the build is the check.
**Check:** build, ctest; the user looks in the game with the aid on.

## Later

- Async asset loading: the engine's `AsyncAssetLoader` (PR #90) is in,
  but the game still loads its textures and meshes synchronously behind
  its own loading screen; adopting it is its own task.
- Ripple normals scaled by wetness (the SSR plan's optional downstream
  note) if wet surfaces need more life than the film gives.
- The march's knobs (maxDistance 80, stepScale 4) are guesses at city
  scale; tune them against what the user sees.