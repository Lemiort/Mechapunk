# Feature Specification: Animated Robots

**Feature Branch**: `004-animated-robots`

**Created**: 2026-12-24

**Status**: Implemented

**Input**: User description: "Replace the box figures with animated robots put together from shared body parts and clothes, which are items of the city, with levels of detail"

## Context

Robots are drawn today as figures of plain boxes. This feature draws them from modelled body parts and clothes, with animation. Those parts and clothes are items of the city, like its cups and tools (REQ-102 to REQ-108), so that robots can later craft, sell and swap them.

Measurements and what the engine can do are in [research.md](research.md).

## User Scenarios & Testing *(mandatory)*

### User Story 1 - The city is full of robot characters (Priority: P1)

A player looks into a street, a train or an open floor and sees robots with bodies, faces and clothes, walking, standing, sitting and sleeping. Robots differ in face, hair, body and clothes, and the same robot looks the same every time they meet it.

**Why this priority**: It is the point of the feature.

**Independent Test**: Open a city, look at a street, a platform, a train, a workplace, a venue and a home at night; note some robots' looks, load the city again and compare.

**Acceptance Scenarios**:

1. **Given** a running city, **When** the player looks at any place where robots are drawn today, **Then** every robot there is made of the new parts and none is a box figure.
2. **Given** a robot that walks, stands, sits in a train or on a chair, or lies in bed, **When** it is seen, **Then** its body moves or rests accordingly, with its feet on the floor or its weight on the furniture.
3. **Given** a robot the player has seen, **When** it changes jobs, moves home, or the city is saved and loaded, **Then** it looks the same.
4. **Given** a crowded street, **When** the player looks at it, **Then** the robots differ in face, hair, body and clothes and do not move in step.
5. **Given** a new robot, **When** it is seen up close, **Then** its body parts and clothes go together, with no gaps and no body showing through its clothes.

---

### User Story 2 - What a robot is made of and wears are its items (Priority: P1)

Every robot comes to the city with its body parts and clothes as items it owns. They are saved with the city, and what the player sees is what the robot has on.

**Why this priority**: Crafting, selling and swapping parts and clothes come later and build on this. Saving them another way first would mean changing it again.

**Independent Test**: Generate a city, save and load it, and compare the items on each robot; change the items on a robot in a test and check that its figure follows.

**Acceptance Scenarios**:

1. **Given** a new city, **When** its robots are listed, **Then** each has a full set of body parts and a suit on it, as items it owns.
2. **Given** a robot that arrives later, **When** it joins the city, **Then** the same is true of it.
3. **Given** a saved city, **When** it is loaded, **Then** every robot has the same items on it and looks the same.
4. **Given** a test that replaces a garment on a robot by another one that fits, **When** the robot is drawn, **Then** it wears the new one.
5. **Given** a robot that leaves the city for good, **When** it is gone, **Then** no item is left on a robot that does not exist.

---

### User Story 3 - Movement fits the game's speed (Priority: P1)

A player pauses, steps a minute, watches at normal speed or runs at x10000, and the robots' movement always makes sense.

**Why this priority**: Animation is what this feature adds, and movement made for normal speed looks broken at the others.

**Independent Test**: Follow one walking and one sitting robot at every speed, and while paused.

**Acceptance Scenarios**:

1. **Given** normal speed, **When** a robot walks, **Then** its feet do not slide over the ground.
2. **Given** a paused city, **When** the player looks around, **Then** every robot holds still.
3. **Given** a speed at which steps are too fast to see, **When** robots move, **Then** they do not flicker.

---

### User Story 4 - Big cities stay smooth (Priority: P2)

A player with 10,000 robots looks from the street up to the whole city, and the game runs at least as smoothly as with the box figures.

**Why this priority**: A detailed robot costs far more to draw than a dozen boxes. The city must stay playable, but this can be tuned once the robots are in.

**Independent Test**: In the same saved city, from the same views, at the same minute, compare the time per picture before and after.

**Acceptance Scenarios**:

1. **Given** a city of 10,000 robots at rush hour, **When** it is seen whole, from above a district and from a street, **Then** no view is slower than before this feature.
2. **Given** a robot that comes closer or moves away, **When** its level of detail changes or small parts are left out, **Then** the change does not catch the eye.
3. **Given** the whole city in view, **When** robots are too small to have a shape, **Then** the streets still look populated.

---

### User Story 5 - The game stays easy to get and to build (Priority: P3)

A player downloads the game or an update without a long wait. Anyone who takes the public source code can build the full game, robots included.

**Why this priority**: It limits how the robots are delivered but adds nothing to see.

**Independent Test**: Measure the release archive; build the game on a machine that has only the public repository, and run it.

**Acceptance Scenarios**:

1. **Given** a release with the new robots, **When** its download is measured, **Then** it is within the limit of SC-005.
2. **Given** a machine with only the public repository, **When** the game is built and started, **Then** all robots and movements are there.
3. **Given** the public repositories and their history, **When** they are searched, **Then** they contain no Mixamo movement.
4. **Given** one damaged or missing part file, **When** the game starts, **Then** it runs, logs the fault, and draws the robots concerned with another part of the same sort or without that garment.

---

### Edge Cases

- A robot lies in bed or sits in a skirt, a long coat or a wide hat: clothes may cut slightly into furniture but must not hide the robot or stand up stiffly.
- Heavy and light bodies use the same beds, chairs, seats, doors and lifts.
- A robot that has lost its legs and crawls to a clinic walks like any other.
- A robot wearing clear plastic or glass: it may be drawn opaque, but must not hide the face or the body behind a white shape.
- Robots seen from afar are enlarged up to six times, as today: the level of detail follows their size on screen.
- A robot is selected, followed or removed while it moves.
- A saved city in which a robot lacks a body part, has two of the same sort, or wears something that has no fit: validation refuses it, as it does other broken states.
- A robot that has lost a hand or its legs: the item stays on the robot and is drawn, because the figure does not show lost parts yet.
- Hair under a hat or a hood: hair that would stick out is not given together with that hat to a new robot, or is hidden.
- Fast-forward at which many game minutes pass per picture: robots are where they are today and take no part of a second to catch up.

## Requirements *(mandatory)*

### Functional Requirements

**Parts and clothes as items**

- **FR-001**: Body parts and garments MUST be items of the city, with everything other items have, and with a design that says which body part or garment it is.
- **FR-002**: An item MUST be able to be on a robot: a body part fitted, a garment worn. That is one more place an item can be, and an item is still never in two places. Items on a robot do not take up its hands.
- **FR-003**: Every robot, in a new city or arriving later, MUST get a full set of body parts and a suit as items it owns.
- **FR-004**: The sets MUST match: body parts of one style, and a suit that goes with that style and has a fit for that body. Which sets exist MUST be data that can be extended.
- **FR-005**: Items on robots MUST be saved with the city and checked when it is loaded.
- **FR-006**: A robot MUST have exactly one of each body part it needs, and only garments that can be worn together on its body.
- **FR-007**: The items on a robot MUST be able to change, and the figure MUST follow. In this feature nothing in the game changes them.
- **FR-008**: The saved condition of the five body parts (REQ-056) MUST stay the only one that counts for a fitted part. Face, jaw, hair and ears are items of their own and have no effect on what a robot can do.

**Looks**

- **FR-009**: Every robot the city view draws MUST be put together from the items on it, in streets, stations, trains, lifts and open floors.
- **FR-010**: The fit of a garment MUST follow from the body and the other clothes; it is not saved.
- **FR-011**: A robot MUST have no gaps, and no body showing through its clothes beyond the flaws the finished characters have.
- **FR-012**: Parts MUST be drawn in the colours they were exported with.
- **FR-013**: Robots MUST keep their proportions and stand on the ground, at the size robots have today to within 10%.

**Movement**

- **FR-014**: There MUST be movements for walking, standing, sitting and lying, and they MUST fit all 4 bodies.
- **FR-015**: The pace of a walking robot's steps MUST follow the distance it covers.
- **FR-016**: Robots doing the same thing side by side MUST NOT move in step. All parts of one robot MUST move as one.
- **FR-017**: Robots MUST hold still while the city is paused, and MUST NOT flicker at any speed.
- **FR-018**: When a robot changes from one movement to another it MUST stay in its place and keep its direction; the change itself may be at once.
- **FR-019**: Where a robot is and which way it faces MUST be decided as today; no robot may be moved by its animation.

**Selection**

- **FR-020**: The selected robot MUST stand out as clearly as today, and picking a robot with the mouse MUST work as today.

**Levels of detail**

- **FR-021**: Each robot MUST have one level of detail at a time, used by all its parts. It follows the height of the whole robot on screen, measured from its chest.
- **FR-022**: All six levels made by hand MUST be delivered, so that a robot looks sharp as close as the camera gets.
- **FR-023**: Far away, small parts MAY be left out step by step. As long as a robot has a shape, its head, chest and legs MUST be drawn.
- **FR-024**: A robot too small to have a shape MUST be drawn as one dot, not one for each part.
- **FR-025**: Robots MUST cast shadows wherever box figures do today.
- **FR-026**: Loading the parts MUST NOT freeze the loading screen.

**Delivery**

- **FR-027**: Everything needed to build and run the game MUST be in the public repositories, under terms that allow it.
- **FR-028**: Mixamo movements MUST NOT enter a public repository or be needed to build the game. The game MUST use movements whose licence allows them to be published, named with their source in the credits.
- **FR-029**: A part that cannot be loaded MUST be logged, and the robot drawn with another of the same sort or without that garment.

**What stays the same**

- **FR-030**: Apart from the new items, the simulation MUST NOT change: choosing parts and clothes MUST NOT shift any other random draw or the id of anything but items, and robots, money and events of the same seed stay as they were.
- **FR-031**: The save version goes up once, by the project's rules for saves.
- **FR-032**: Once all robots are drawn from parts, the box figure MUST be removed, with the requirements and tests that describe it brought up to date. REQ-066 and the figure part of REQ-016 MUST be marked as not shown for now, not deleted.

### Key Entities

- **Body part**: an item fitted to a robot, such as a face, hair, a torso or legs.
- **Garment**: an item a robot wears, such as a hoodie or a hat.
- **Design**: which body part or garment an item is; decides its model.
- **Set**: body parts of one style, or the garments of one suit, given together to a new robot.
- **Fit**: the shape of a garment for one body and for what is worn over it; worked out, never saved.
- **Movement**: a named animation, such as walking or sitting, that fits every robot.

## Success Criteria *(mandatory)*

### Measurable Outcomes

Measured on the development PC in a 1080p window, against the build before this feature.

- **SC-001**: No box figure is left in any view of a city of 10,000 robots.
- **SC-002**: At 10,000 robots at rush hour, the average time per picture is no longer than before in each of three fixed views: whole city, district and street.
- **SC-003**: In the same views, the slowest 1% of pictures take at most 10% longer than before.
- **SC-004**: The robots take at most 1 GB of graphics memory, and the game reaches the main menu at most 3 seconds later than before.
- **SC-005**: The release download is at most 270 MB (54 MB today).
- **SC-006**: The selected robot is found at a glance in a street of at least 50 robots.
- **SC-007**: At normal speed, the planted foot of a walking robot slides less than 5 cm per step.
- **SC-008**: Event logs of the same seed are byte for byte identical before and after the feature, and saves differ only in the save version and the items.
- **SC-009**: After saving and loading, every robot in a city of 10,000 has the same items on it.
- **SC-010**: The user finds no visible fault that spoils the picture in a walk through a street, a train, a home, a workplace and a venue.

## Assumptions

- New robots get whole suits, because the fits for those exist. Mixing single garments freely comes later.
- The parts are exported already and are used as they are.
- Movements for sitting and lying can be found under a licence that allows publishing them.
- The limits in SC-004 and SC-005 are estimates, checked in planning.
- The size of saves is not a concern of this feature.

**Out of scope**

- A colour for each item.
- Robots buying, crafting, selling, swapping or wearing out parts and clothes, and clothes for work.
- Limps, missing hands, damage, held items and gang colours on the figure.
- Smooth changes between movements, dancing, running and moods.
- Cities of more than 10,000 robots.
