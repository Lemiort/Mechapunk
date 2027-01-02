# Rendering and weather

How the city is drawn and feels: the inside cutaway, screen-space reflections, the wet look, noir weather and sign ads.

REQ coverage: REQ-133..REQ-139, REQ-202..REQ-209, REQ-213..REQ-218, REQ-332, REQ-359..REQ-361.

## Implemented rules

- REQ-133 | Save format v73: a construction-raised building records the home demand each floor's plan read (a floor-to-demand list, empty for generated buildings); the v73 fixture loads and round-trips. | sim/include/mechapunk/sim/City.hpp, sim/src/ConstructionFloors.cpp
- REQ-134 | [visual] Opening a building re-plans its interior as the sim cut it and draws the lab's cutaway - walls, doors and furniture at the cut height - replacing the old wall boxes. | app/CityInteriors.cpp
- REQ-135 | Room picking tiles are the plan's unit rectangles; each saved home or store room's unit index matches its floor's re-planned units by class/shop. | app/CityInteriors.cpp, tests/InteriorCutTests.cpp
- REQ-136 | Robots stand at the room's furniture: residents sleep on beds, sitters on sofas or chairs, workers at desks or before workbenches and machines, facing them, staff behind counters. | app/FloorRooms.cpp
- REQ-332 | Everyone who sleeps in a home has a bed and a place by day of its own there, never another's, and lies in the middle of the bed; a studio whose alcove is too small for a bed has it in the room. | app/FloorRooms.cpp, app/LabInteriorRooms.cpp, app/RobotMotion.cpp, tests/FloorRoomsTests.cpp, tests/RobotMotionTests.cpp
- REQ-358 | Nobody stands in another (user, 2027-01-01: robots picked the same place in shops). Places in a room are at least 0.5 m apart, and 0.38 m where a full house needs it; a desk with a chair or two facing shelves give one place. A room has a place for every guest, for all its staff past those behind the counter, and in a workplace for 24 couriers. Staff stand behind the counter first, then on the free floor, and at last wherever a place is free, as do guests; in a workplace its workers have the machines and desks before couriers. Pallets leave the places free where there is room; a robot keeps its place while it stays. | app/FloorRooms.cpp, app/RoomSpots.cpp, app/CityRobots.cpp, app/CartonRooms.cpp; tests/RoomSpotsTests.cpp, tests/BusinessRoomsTests.cpp
- REQ-359 | Furniture and goods are made of something (user, 2027-01-01: boxes and shelves were glassy, like mirrors). Each mesh inside a building has a material of its own: cardboard, wood, painted steel, plastic, ceramic, fabric. None of them mirrors the room, in rain either: reflections are left to glass, polished metal, lacquer, car paint and wet surfaces outdoors. Lifts are painted steel. | app/Finish.hpp, app/FurnitureLook.cpp, app/KitLook.cpp, app/CartonShelves.cpp, app/CityLifts.cpp | tests/FurnitureLookTests.cpp, tests/GraphicsSettingsTests.cpp
- REQ-360 | Wood shows its grain (user, 2027-01-02). Bare wood - furniture, pallets, park benches, tree trunks - has the grain along its width, or up it on wardrobes and whatever is taller than wide; painted wood stays plain. Boxes and paper bags stay a plain, smooth colour: a texture of flutes and blotches was tried and refused (user, 2027-01-02: a real box is smooth outside). The colours are the game's own. | app/Finish.hpp, app/FurnitureLook.cpp, app/CartonShelves.cpp, app/Props.cpp, assets/shaders/Textured.fsh, scripts/make_wood_textures.py | tests/FurnitureLookTests.cpp, tests/BootAssetsTests.cpp
- REQ-361 | Hospital staff stand (user, 2027-01-02: "being sick in hospital counts as a job?" - the robots in the ward's beds were its workers). A bed or a bunk in a workspace is stood at, before its front and facing it, as a machine is; whoever works in a room with beds never takes one, in a clinic too. Clinic guests and residents at home lie as before. | app/FloorRooms.cpp, app/RoomSpots.cpp; tests/FloorRoomsTests.cpp, tests/BusinessRoomsTests.cpp
- REQ-137 | Every room's way runs from its spot through the unit door, floor openings, the core, the stair and the lobby out to the pavement, crossing no wall. | app/PlanWays.hpp
- REQ-138 | [visual] The cutaway's massing walls, slab, lamps and lift cars are drawn from the kit pieces and the plan's shafts; the open floor's window glass is transparent. | app/CityInteriors.cpp
- REQ-139 | [historical-proof] The old floor-plan pipeline (Interior*, Massing, Plates, PlanFloor) is deleted; rooms, spots, tiles and ways come from the re-planned units. | app/FloorRooms.cpp
- REQ-202 | [visual] Screen-space reflections run in the city renderer on the fresh NEE master: a deferred march at city scale (1 km reach, 128 steps at 12-pixel steps, 0.05 thickness - the tested starting values the Graphics Settings menu opens from), analytic sky fallback, roughness gate (full 0.30, none 0.45: only glass, polished metal and wet surfaces, REQ-359). The march's depth slack follows the camera's near plane, so reflections also show from close up (2026-12-23: before, an offscreen probe of the train found none at 10 to 100 m). | app/GameRenderer.cpp
- REQ-203 | [visual] While it rains, streets, walls and grounds mirror the city; wet surfaces reflect more than dry ones. | app/GameRenderer.cpp, app/MaterialPalette.cpp, assets/shaders/Plain.fsh
- REQ-204 | [visual] Glass (Gloss 0.22) and metal (1.0/0.3) reflect always, passing the gate with no material work. | app/Finish.hpp
- REQ-205 | [visual] Rain splits a darkening soak from a water film that drops roughness toward 0.2: drizzle stays matte, a usual rain reflects at half weight, a heavy spell fully. | assets/shaders/Plain.fsh, app/MaterialPalette.cpp
- REQ-206 | [visual] The City panel's "Force rain" aid: a checkbox with slider (10-100, heavy at 80) overriding the weather's rain, to check the wet look without waiting. | app/Game.hpp, app/GamePanels.cpp
- REQ-207 | Dry spells last 4-24 hours and rain spells 1-10 hours, so rain falls about a quarter of the time instead of a seventh. | sim/src/Weather.cpp, tests/WeatherTests.cpp
- REQ-208 | kMinRain is 25: every spell brings real rain or heavier; drizzle is only reachable through the City panel's Force-rain aid. | sim/src/Weather.cpp, tests/WeatherTests.cpp
- REQ-209 | The heaviness square stays, so light rain is still more common than heavy (about two thirds to one third). | sim/src/Weather.cpp, tests/WeatherTests.cpp
- REQ-213 | Every PieceKind::Sign piece - rooftop billboards, beacon-beam panels, blade signs, storefront and factory bands - wears a poster of the Ozon671 universe instead of a plain glow. | app/BuildingKitInternal.hpp
- REQ-214 | [visual] Sixteen posters: four Ozon671 artworks (Brepsi standard and merch, Колхоз vodka, Тихий Дэн audiobook) in four shapes - blade 512x1024, panel 640x800, board 1000x400, band 2048x256. | app/SignAds.cpp
- REQ-215 | The poster pick is deterministic from the piece's face and the Hash of the building's seed and the sign's number: the same building wears the same ads every session. | app/SignAds.cpp
- REQ-216 | The hospital's lit cross stays neon (its ad is cleared - the cross is the hospital's own sign). | app/BuildingFeatures.cpp
- REQ-217 | [visual] Posters are lit materials: emissive glows at night (SetGlow scales it), metallic 0, roughness 0.4, outdoors so rain wets them; a file that did not load leaves the sign's glow. | app/MaterialPalette.cpp
- REQ-218 | Billboards stand on some roofs only: KitParams::billboardChance (default 0.1) rolls the building's seed, and ~10% of roofs carry one; dishes and antennas stay on every roof; the lab gets a slider. | app/BuildingFeatures.cpp, tests/BuildingKitTests.cpp

## Pending user checks

- User to look at the cutaway in the game; check the workplaces' ground floors first (known soft spot: a room without a valid saved unit gets the next free one in room order, which after kind changes can put a robot in the next unit).
- User to check the noir rain in the game (checked with the Force-rain aid).
- User to check the sign ads in the game: every sign kind wears a poster in its own shape, the hospital's cross stays neon, a poster glows at night and wets in the rain, and the same building wears the same ads every session.

