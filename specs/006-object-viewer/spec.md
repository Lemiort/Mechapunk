# Feature Specification: Object Viewer

**Feature Branch**: `006-object-viewer`

**Created**: 2026-12-27

**Status**: Implemented

**Input**: User description: "A viewer of the objects in the game, without running the game and waiting for the special conditions under which they appear. Objects as objects, not 3D models. Unused ones are marked as unused. With a switch for levels of detail. A robot can be viewed whole and its parts switched, a full character editor without saving. Robot parts are also seen as items, because it will be possible to drop them in a room or elsewhere, where they are drawn as separate objects: as they are, put on the ground by their bounding box."

## Context

Many objects of the game appear only under conditions: a building site needs a construction project, a depot needs a metro line, a robot in one outfit has to be found among thousands. To look at one, the user has to run a city and wait. Today's building lab shows one building with its generator controls, and nothing else.

This feature grows the lab into a viewer of every object. An **object** is a thing as it is known in the game: "bed" is the bed as it stands in a room, with its bedding and lit parts, not one of the model files it is made of.

Registry: REQ-258 to REQ-261 and REQ-293 to REQ-296 in `docs/requirements/building-lab.md`.

## Clarifications

### Session 2026-12-27

- Q: Should whole furnished rooms, such as a bar, a clinic or an apartment, be objects you can pick from the list? → A: Not in this version, but listed as a planned later addition.
- Q: Should the list also name items that exist in the game's data but have no appearance yet, such as cups, tools and weapons? → A: Yes, each shown as a plain placeholder box of about the right size.
- Q: Should the viewer be able to show two or more objects next to each other? → A: No, one object at a time.
- Q: Should a robot's two arms be one part, or a left and a right arm that can be changed and dropped separately? → A: A pair in this version, with separate arms listed as a planned later addition.
- Q: Should the viewer be included in the game that players download? → A: Yes, as a separate program in the download, without a menu entry.

## User Scenarios & Testing *(mandatory)*

### User Story 1 - Look at any object at once (Priority: P1)

The user opens the viewer, finds an object by its everyday name, and sees it alone on the ground as it looks in the game. No city runs and no save is opened.

**Why this priority**: This is the purpose of the feature. With furniture, building parts and street objects alone it is already useful.

**Independent Test**: Open the viewer, find "hospital bed", "street lamp" and an apartment block, and compare each with the same object in a city.

**Acceptance Scenarios**:

1. **Given** the viewer is open, **When** the user types part of a name, **Then** the list shows only the objects with that text in their names, by group.
2. **Given** the list, **When** the user picks an object, **Then** it stands alone on the ground, complete, and all of it is in view.
3. **Given** an object, **When** the user turns, zooms or moves the camera, or changes the daylight, **Then** the object can be seen from every side, from close by and from afar, by day and by night.
4. **Given** the user picks "building", **When** it is shown, **Then** every control today's building lab has is there and works as before.
5. **Given** the viewer is started with the name of an object, **When** it opens, **Then** that object is shown.

---

### User Story 2 - Choose the state instead of waiting for it (Priority: P1)

The user puts an object in any state it can have in the game: a building half built, a train with open doors, a depot on a roof.

**Why this priority**: Waiting for special conditions is the problem the user named.

**Independent Test**: Show a building site with a chosen number of floors, a train with open doors at night, and a depot, each within seconds of starting the viewer.

**Acceptance Scenarios**:

1. **Given** a building, **When** the user chooses "going up or coming down" and a number of floors, **Then** it is shown as the game shows such a site.
2. **Given** a finished building, **When** the user opens a floor, **Then** the inside of that floor is seen.
3. **Given** a train, **When** the user changes its doors, its lamps, the number of its cars or lets it roll, **Then** the train shows it.
4. **Given** any object, **When** the user changes its state, **Then** the camera stays where it is.

---

### User Story 3 - Put a robot together part by part (Priority: P2)

The user views a whole robot and changes it freely: every body part and every garment by itself, while it stands, walks, sits or lies.

**Why this priority**: The user's own example of use. It needs the viewer of story 1 first.

**Independent Test**: Start from an outfit, change the head, one hand and the legs to other styles, take off a garment, remove the other hand, and let the robot walk.

**Acceptance Scenarios**:

1. **Given** a robot, **When** the user starts from an outfit, from a random look, or from a robot of a city by the city's seed and the robot's number, **Then** that look is shown.
2. **Given** a robot, **When** the user changes one part or garment, **Then** only that changes; movement and camera stay as they are.
3. **Given** any body part, **When** the user chooses "none", **Then** the robot is shown without it.
4. **Given** a mix no robot of the game can have, **When** it is shown, **Then** it is drawn all the same, and the viewer says that the game does not have it and why.
5. **Given** a robot put together by the user, **When** the viewer is closed, **Then** nothing of it is kept.

---

### User Story 4 - See a robot's parts and clothes as items (Priority: P2)

The user views a pair of arms, a hand, a hat or a coat as an object of its own, as it will lie in a room once robots can drop things.

**Why this priority**: It prepares dropped parts in the game, and shows early which models are not fit to be seen without a body.

**Independent Test**: Go through all body parts and garments as objects and check how each lies on the ground.

**Acceptance Scenarios**:

1. **Given** the list, **When** the user picks a body part or garment, **Then** it is shown without a robot, in its own shape, neither turned nor folded.
2. **Given** such an item, **When** it is placed, **Then** the bottom of its bounding box is on the ground and the middle of the box is over its place.
3. **Given** a robot in the viewer, **When** the user opens one of its parts as an object and goes back, **Then** the robot is as it was left.

---

### User Story 5 - Compare levels of detail (Priority: P2)

The user switches an object between its levels of detail and compares them from the same place.

**Why this priority**: The game picks levels by distance, so a simple form cannot be seen from close by there.

**Independent Test**: Show a building of each style at each level from the same place.

**Acceptance Scenarios**:

1. **Given** an object with levels, **When** the user chooses one, **Then** it is shown at that level at every distance.
2. **Given** "as in the game" is chosen, **When** the user zooms out, **Then** the level changes at the distances of the game, and the viewer shows the level and the distance.
3. **Given** a building at night, **When** the user switches levels, **Then** the same windows are lit.
4. **Given** an object without levels, **When** it is shown, **Then** the viewer says that it has only one.

---

### User Story 6 - Know what the game does not use (Priority: P3)

The user sees in the list which objects the game has but never shows.

**Why this priority**: Helpful for tidying up, but not needed to view objects.

**Independent Test**: Compare the marks with the objects that appear in generated buildings and in the city.

**Acceptance Scenarios**:

1. **Given** an object the game never shows, **When** it is listed, **Then** it is marked "unused" and can be viewed like any other.
2. **Given** the user hides unused objects, **When** the list is shown, **Then** they are left out; at the start they are shown.
3. **Given** an unused object that the game begins to use, **When** the project's checks run, **Then** the outdated mark is reported.

---

### Edge Cases

- A model or picture is missing or damaged: the viewer names it, draws the rest and keeps running.
- The robots' files are missing: the viewer says so; all other objects can still be viewed.
- The viewer is started with a name no object has: it says so and opens with the list.
- Very small and very large objects, from an ear to a skyscraper: each is fully in view when picked, and small ones can be seen from close by.
- Clothes on a mix they were not made for cut into each other or leave gaps: this is accepted, and the viewer says so.
- Hair under a hat that hides it in the game: drawn when chosen, and named as a look the game does not have.
- All parts of a robot are set to "none": nothing is drawn, and the choices stay.
- Body parts whose open ends or insides show without a body: drawn as they are, and listed for later work on the models.
- A building style or wall without a simple form: the viewer says why that level cannot be shown.
- An open floor or a building site has one level only.
- An item without a model: a placeholder box of its size, marked "no model yet", with one level.

## Requirements *(mandatory)*

### Functional Requirements

**Objects**

- **FR-001**: The viewer MUST show objects without running a city and without opening a save.
- **FR-002**: It MUST list objects by group under everyday names: buildings, furniture, building parts, street, metro, robots, robot parts and clothes, other items, and the old box props. It MUST NOT offer model files.
- **FR-003**: The list MUST hold every building style, every piece of furniture and building part, the street lamp, tree, park bench, park, signs with each poster, the train, station platform, viaduct, buffer stop and depot, every robot outfit, every body part and garment, and every other kind of item in the game's data: plate, cup, bottle, meal, snack, coolant, battery, wrench, welder, scanner, baton, knife, pipe, pistol, bag and parcel.
- **FR-004**: The user MUST be able to filter the list by text.
- **FR-005**: An object MUST look as it does in the game: same shape, colours, surfaces, glow and glass. It MUST follow later changes of the game without a second change for the viewer.
- **FR-006**: The viewer MUST show the size of the object in metres, with a one-metre grid on the ground.
- **FR-007**: The viewer MUST be able to start with a named object.
- **FR-032**: The viewer MUST show one object at a time; picking another replaces it.

**View**

- **FR-008**: Picking an object MUST bring all of it into view. Changing its state MUST NOT move the camera.
- **FR-009**: The user MUST be able to turn, zoom and move the camera, and to come as near as half a metre.
- **FR-010**: The time of day MUST be adjustable for every object, with the sun and sky of the game at that time. Objects with lights of their own MUST light up in the dark as in the game.

**States**

- **FR-011**: Every state named in FR-012, FR-013 and FR-016, the upholstery colour of furniture and the poster of a sign MUST be a choice in the viewer. Other conditions are not part of this version.
- **FR-012**: Buildings MUST offer: finished, open at a floor, and going up or coming down with a number of floors; and MUST keep all controls of today's building lab.
- **FR-013**: The train MUST offer one or two cars, doors from closed to open, lamps, and rolling. The depot MUST offer its place, at the city's edge or on a roof, and the number of its tracks. The park MUST offer its size and variant.

**Robots**

- **FR-014**: The user MUST be able to change by itself each of: face, jaw, ears, hair, torso, arms (both as one part), left hand, right hand, legs, each also "none"; and to put on or take off each garment by itself. Body styles MAY be mixed.
- **FR-015**: The user MUST be able to start from any outfit, a random look, or a robot of a city given by seed and number.
- **FR-016**: The robot MUST be shown standing, walking on the spot, sitting or lying, moving or held still.
- **FR-017**: Every mix MUST be drawn. For a mix the game does not have, the viewer MUST say so and give the reason.
- **FR-018**: A robot put together in the viewer MUST NOT be saved.

**Robot parts and clothes as items**

- **FR-019**: Each body part and garment MUST be viewable without a robot, in its own shape, neither turned, folded nor crumpled.
- **FR-020**: It MUST be placed by its bounding box: the bottom on the ground, the middle over its place.
- **FR-021**: The game MUST be able to use the same way of drawing for dropped items later.
- **FR-022**: The user MUST be able to go from a robot to one of its parts as an object, and back to the robot as it was left.
- **FR-023**: Body parts and garments with open ends or visible insides MUST be listed in the results of this feature.

**Levels of detail**

- **FR-024**: Every object with levels MUST have a switch: "as in the game", or one level held at every distance. This holds for buildings, the viaduct, robots, and robot parts as items.
- **FR-025**: With "as in the game" the level MUST change where it does in the game, and the viewer MUST show the current level and distance.
- **FR-026**: The user MUST be able to go to the next level with one key, without moving the camera.

**Unused objects**

- **FR-027**: Objects the game never shows MUST be marked "unused", MUST be viewable, and MAY be hidden by the user.
- **FR-028**: A wrong mark MUST be found by the project's checks.

**Items without a model**

- **FR-030**: An item the game has no model for MUST be shown as a plain box of about its real size, placed as FR-020 says, and MUST be marked "no model yet" in the list and in the view, so that nobody takes the box for its look. This mark is separate from "unused".
- **FR-031**: The placeholder boxes MUST be seen in the viewer only, not in the game. When an item gets a model, the viewer MUST show the model instead.

**Delivery**

- **FR-033**: The viewer MUST be part of the game's download and of its updates, as a program of its own beside the game. The game's menus MUST NOT offer it.
- **FR-034**: It MUST run from the downloaded folder on a PC without the development tools, with every object of FR-003, and MUST NOT need the game to be running or a city to exist.

**What stays the same**

- **FR-029**: The game's picture, the simulation, the generation of buildings and saved cities MUST NOT change.

### Key Entities

- **Object**: a thing as it is known in the game, with a name, a group, its states, its levels and whether the game uses it.
- **State**: one choice that changes how an object looks, such as open doors or the number of floors.
- **Level**: how much of an object is drawn.
- **Look**: the body parts and garments a robot is put together from; either one the game can have or a free mix.
- **Item**: a thing robots can own, wear or carry, shown by itself: a body part, a garment, or another item such as a cup or a tool.
- **Placeholder**: a plain box of about an item's real size, shown while the item has no model.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: Any object is in view within 15 seconds of starting the viewer on the development PC, and within 2 seconds of picking it once the viewer is open; the first robot or robot part may take 5 seconds.
- **SC-002**: Every object of FR-003 can be shown: none is missing from the list and none stays empty.
- **SC-003**: For at least one object of each group that the game shows, the user finds no difference between the viewer and the game in pictures side by side.
- **SC-004**: Each state of FR-012, FR-013 and FR-016 is reached with at most three actions after the object is picked.
- **SC-005**: All 64 outfits look in the viewer as in the game, and every body part can be changed for every other of its kind without an empty picture.
- **SC-006**: All 77 body parts and garments, and all placeholder boxes, lie on the ground as items: none floats or sinks in.
- **SC-007**: All 18 building styles can be seen at each of their levels from the same place.
- **SC-008**: Pictures of a city before and after this feature are the same.
- **SC-009**: The user confirms that the viewer spares them running a city to look at an object.
- **SC-010**: In the folder of a finished download, on a PC without the development tools, the viewer starts and shows at least one object of each group. The download grows by at most 10 MB.

## Assumptions

- The viewer is made first for the developer of the game. Players get the same program with the download, without a simpler interface for them.
- The viewer grows out of the building lab and replaces it.
- The sizes of the placeholder boxes are chosen by hand from everyday things, as the game's data has none.
- Surroundings are the ground, the grid, and for a building its street.
- The number of 44 unused box props, found by a first look at the code, is confirmed or corrected during the work.
- The clear raincoat is drawn opaque, because the game cannot yet draw see-through clothes on robots. Its outfits are marked "unused".
- The size in SC-010 was checked in planning and holds. The times in SC-001 look safe and are measured during the work.
- Robots can be held at one level: planning tried it. A roof depot without its metro line looks possible from the code but was not tried; the metro step begins with it, and if it cannot be done, the user decides.

**Planned for later**

- Whole furnished rooms, such as a bar, a clinic or an apartment, as objects of their own. In this version they are seen by opening a floor of a building that has them.
- A left and a right arm as parts of their own. In this version both arms are one part, as in the game's data and models: they change, disappear and lie on the ground as a pair.

**Out of scope**

- Dropping parts or clothes in the game, and robots without a part in the game. This belongs to the paused plan for items (REQ-263).
- Models for items that have none, such as cups, tools and weapons.
- Weather, sounds, crowds, and several objects side by side.
- Saving or loading robots, changing objects for the game, and free recolouring beyond what the building lab has today.
- Mending models, and new models for crumpled or folded clothes.
