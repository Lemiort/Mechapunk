# Feature Specification: Civic Centre

**Feature Branch**: `008-civic-centre`

**Created**: 2026-12-28

**Status**: Implemented

**Input**: User description: "Central square, central train station and city hall building. The game starts with City Hall on one side of the square, the central station on the opposite side, the starting dorm on the third and a workshop on the fourth. City Hall is a heavy, monumental block with a tall clock, visible from across the city. Intercity trains need a new train model and reuse the viaducts; the station is a dead end, so half of the city is free of intercity tracks. Metro lines can dive under ground and pass the square there. The square is a real destination: robots hang out and watch street performers."

## Context

The city has no middle. Parks are only drawn where land is left over, and City Hall collects taxes without having a building. Newcomers appear in their new homes overnight, without having come from anywhere.

This feature gives every city a civic centre: a square with City Hall and an intercity station facing each other across it. Newcomers arrive by train, and robots get a free place to meet.

```
            City Hall + clock tower
   ============= street =============
    Dorm  |      CENTRAL SQUARE     |  Workshop
   ============= street =============   <- metro, underground
             Central Station
                   | |
                   | |  <- intercity viaduct, out of the city
```

Registry: REQ-302 to REQ-316, in `docs/requirements/civic-centre.md`, written as the first task.

## Clarifications

### Session 2026-12-28

- Q: Is the central station a metro hub or an intercity station? → A: Both. Intercity trains are visible, with a train model of their own, on viaducts like the metro's; the station has a model of its own.
- Q: Does a growing town get the centre later? → A: No, it starts with it: City Hall and the station on opposite sides of the square, the dormitory and the workshop on the other two.
- Q: Is the square scenery or a place robots go to? → A: A place robots go to. First version: hanging out, and watching a street performer.
- Q: What does City Hall look like? → A: A heavy, monumental block with a tall clock, visible from across the city.
- Q: Do intercity trains run through the city? → A: No. The station is a dead end, so half of the city has no intercity tracks.
- Q: Where does the metro pass the square? → A: Underground, below the street between the square and the station, with exits to both.
- Q: What do the station and the train look like? → A: A big arched hall of steel and glass, and a long, streamlined train clearly different from the yellow metro.

## User Scenarios & Testing *(mandatory)*

### User Story 1 - A city with a middle (Priority: P1)

The user starts a town and sees a paved square with four sides: City Hall, the station, the dormitory and the workshop. As the town grows round it, the square stays open and stays in the middle.

**Why this priority**: Everything else stands on this land.

**Independent Test**: Start towns and full cities on several seeds, let the towns grow, and check the square and its four sides. This story keeps the land for City Hall and the station; the buildings come with stories 2 and 3, and scenarios 1 to 3 are complete with them.

**Acceptance Scenarios**:

1. **Given** a new town, **When** it opens, **Then** the block in its middle is the square, and City Hall, the station, the dormitory and the workshop each face it from a side of their own, City Hall opposite the station.
2. **Given** a town that has grown for years, **When** the user looks at the square, **Then** nothing has been built on it, and City Hall and the station still stand.
3. **Given** a new full-size city, **When** it opens, **Then** it has a square with City Hall and the station on opposite sides.
4. **Given** the square, **When** the user looks at it, **Then** it has paving, trees, benches, lamps and a monument.

---

### User Story 2 - City Hall works in a building (Priority: P1)

The user finds City Hall by its clock tower from anywhere in the city, reads the time on it, and sees clerks at work inside.

**Why this priority**: It is the landmark of the city, and gives an organization that already exists a place.

**Independent Test**: Look for the tower from the edges of a full-size city by day and night; follow a clerk through a day.

**Acceptance Scenarios**:

1. **Given** a city, **When** the user looks from its edge towards the middle, **Then** the tower rises above the homes round it.
2. **Given** any minute of the game, **When** the user looks at a clock face, **Then** its hands show the game's time; at night the faces are lit.
3. **Given** a working day, **When** the clerks' shift starts, **Then** they walk in, work in their offices and are paid by City Hall.
4. **Given** the user selects City Hall as an organization or as a building, **When** its page opens, **Then** each leads to the other.

---

### User Story 3 - Newcomers arrive by train (Priority: P1)

The user watches an intercity train come in on its viaduct, stop in the station's hall, and let newcomers out, who walk or ride to their new homes. The train changes ends and leaves the way it came.

**Why this priority**: It makes the city's growth visible, and ends the one place where robots appear from nowhere.

**Independent Test**: In a town with free beds and jobs, follow a newcomer from the train to its home.

**Acceptance Scenarios**:

1. **Given** the city is to receive a newcomer, **When** the next train arrives, **Then** the newcomer gets off it and travels home the way every robot travels.
2. **Given** a train at the platform, **When** it leaves, **Then** it goes back the way it came, driven from its other end.
3. **Given** a newcomer on the way, **When** others look for a home, **Then** the home chosen for the newcomer is not given to them.
4. **Given** a city without room for newcomers, **When** the timetable says so, **Then** trains still come and go.
5. **Given** the whole city, **When** the user looks at the half on City Hall's side of the square, **Then** it has no intercity track.

---

### User Story 4 - Life on the square (Priority: P2)

Robots come to the square in their free time. They sit on benches or stand and talk, and in the evening gather round a robot that plays music.

**Why this priority**: It fills the square, and gives robots without money somewhere to go. It needs the square of story 1.

**Independent Test**: Watch the square on a dry and on a rainy day, at noon, in the evening and late at night.

**Acceptance Scenarios**:

1. **Given** a lonely robot with no money, **When** it has free time, **Then** it can go to the square, pay nothing, and be less lonely after it.
2. **Given** a dry evening, **When** a performer plays, **Then** robots gather round it, enjoy it, and some leave a tip that the performer receives.
3. **Given** rain, **When** robots choose where to go, **Then** fewer choose the square than in dry weather, and no performer plays.
4. **Given** the user selects the square, **When** its page opens, **Then** it shows who is there and whether somebody is performing.

---

### User Story 5 - The metro dives under the centre (Priority: P3)

A metro line goes down a ramp before the centre, stops underground between the square and the station, and comes up again beyond. Riders come up into the square or into the station's hall.

**Why this priority**: The largest change to the tracks. The centre works without it, for the town starts without a metro.

**Independent Test**: Let a town grow until a line serves the centre, and follow a rider from the train to the square and another to an intercity platform.

**Acceptance Scenarios**:

1. **Given** a line that serves the centre, **When** the user follows a train, **Then** it runs down a ramp, stops underground, and comes up again without a jump.
2. **Given** a rider getting off there, **When** it leaves the station, **Then** it comes out at the square or in the station's hall, whichever is nearer its goal.
3. **Given** the underground station, **When** the user selects it, **Then** the ground above is cut away, and trains and riders are seen.
4. **Given** two lines that serve the centre, **When** both pass, **Then** they cross without meeting, and riders can change between them.

---

### Edge Cases

- A town of 30 robots cannot staff a large City Hall: it starts with few clerks and hires more as the town grows.
- City Hall is short of money: it borrows as it does today; the building is never sold, closed or taken down.
- No home is free any more when a newcomer gets off: this cannot happen, since the home is held from the moment the newcomer is chosen.
- A newcomer's train arrives late in the evening, after the metro has stopped: the newcomer walks.
- The town's streets grow past the end of what was open land: the strip of the intercity track stays free, and new streets pass under the viaduct.
- A metro line crosses the intercity viaduct: it passes under it.
- A ramp needs a long block: the blocks round the square have fixed lengths that leave room for one, so every city can have its underground station.
- Rain starts while the square is full: robots leave it for home or another place, the performer too.
- The square is full: robots choose another place, as with any full venue.
- The performer has to go to work or home: the music ends, and the crowd breaks up.
- A robot can hold only as much as before; tips are money, not items.
- A saved game is loaded with a train under way, newcomers aboard and a performance running: all go on.

## Requirements *(mandatory)*

### Functional Requirements

**The centre**

- **FR-001**: Every new city, a growing town as well as a full-size one, MUST have a central square that takes a whole block in the middle of the street grid.
- **FR-002**: City Hall and the central station MUST face the square from opposite sides. In a growing town the starting dormitory and workshop MUST face it from the other two.
- **FR-003**: Nothing MUST ever be built on the square, and City Hall and the station MUST NOT be demolished or redeveloped.
- **FR-004**: The square MUST stay the middle of the city as streets are added.
- **FR-005**: The square MUST have paving, trees, benches, lamps and a monument.
- **FR-006**: The same seed MUST give the same centre on every machine.

**City Hall**

- **FR-007**: City Hall MUST be a heavy, monumental building with a clock tower taller than any home the city can build with the default settings.
- **FR-008**: The tower MUST have a clock face on each of its four sides that shows the time of the game and is lit in the dark.
- **FR-009**: City Hall MUST have an inside with a tall entrance hall and a grand stair, offices up both towers, a council chamber and a ceremony hall, that can be opened and looked at like other buildings.
- **FR-010**: City Hall MUST employ clerks, whose number follows the population, and pay them from its own money.
- **FR-011**: The building MUST belong to the City Hall organization, and each MUST be reachable from the other's page.

**Central station and intercity trains**

- **FR-012**: The station MUST be an arched hall of steel and glass that faces the square, with intercity platforms long enough for the whole train.
- **FR-013**: The intercity track MUST end in the station, and run from it in a straight line away from the square, on a viaduct, until out of the city. The half of the city on City Hall's side MUST have no intercity track.
- **FR-014**: The strip of land under the track MUST be kept free of buildings from the start, also where the city has not grown to yet. Streets and metro lines MUST be able to pass under it.
- **FR-015**: Intercity trains MUST run to a fixed timetable every day, whether or not anybody is aboard, and leave from their other end.
- **FR-016**: The intercity train MUST have a model of its own: longer than a metro train, streamlined, and not yellow.
- **FR-017**: Trains MUST NOT appear or vanish in plain sight at the far end of the track.

**Newcomers**

- **FR-018**: Every robot that joins a running city, as an addition or in place of a scrapped one, MUST arrive on an intercity train.
- **FR-019**: From the platform a newcomer MUST travel home by the rules every robot travels by. It MUST NOT appear anywhere else.
- **FR-020**: The home and the job chosen for a newcomer MUST be held for it until it arrives.
- **FR-021**: A newcomer's savings MUST come into the city's money when it arrives, and be counted as today.
- **FR-022**: How many newcomers come MUST follow the rules of today; only when and how they arrive changes.

**Life on the square**

- **FR-023**: Robots MUST be able to choose the square in their free time like any other place, weighed by their needs, the way there and the time.
- **FR-024**: A visit MUST be free, and MUST improve company; watching a performer MUST improve fun as well.
- **FR-025**: On the square robots MUST be seen sitting on benches, standing and talking, or standing round the performer.
- **FR-026**: On dry evenings a robot in its free time MAY perform. At most one MUST perform at a time.
- **FR-027**: Watchers MAY tip. A tip MUST go from the watcher to the performer, so that money adds up.
- **FR-028**: Rain MUST make the square less attractive and end a performance.
- **FR-029**: The square MUST have a page that shows its visitors and the performance.

**Underground metro**

- **FR-030**: Metro lines MUST be able to go under ground and come up again by ramps. A ramp MUST NOT cut through a street crossing.
- **FR-031**: Lines that serve the centre MUST stop below the street between the square and the station, with ways out to both. Two lines there MUST cross on different levels.
- **FR-032**: The user MUST be able to see into the underground station and follow trains and riders there.
- **FR-033**: The first buildings of the centre MUST NOT make the metro of a growing town open earlier than it would for the town's other buildings.

**For all of it**

- **FR-034**: Saving and loading MUST keep every part of this feature. Games saved before it are not supported.
- **FR-035**: City Hall, the station, the intercity train and the square's objects MUST be in the object viewer.

### Key Entities

- **Central square**: the open block in the middle of the city; a place robots visit, owned by City Hall, with a number of places and no price.
- **City Hall building**: the seat of the City Hall organization, with offices and clerks.
- **Central station**: the hall at the end of the intercity track, and the exits of the metro station below the street.
- **Intercity train**: a timetabled train that brings newcomers.
- **Newcomer on the way**: a robot chosen to join the city, with a home and perhaps a job held for it, until its train arrives.
- **Performance**: one robot playing on the square, its watchers and their tips.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: On all of seeds 1 to 20, for a town and for a full-size city, the square is a whole block in the middle with City Hall and the station on opposite sides.
- **SC-002**: A town that has grown to thousands of robots (300 days since REQ-318, 1000 before) still has an empty square, both civic buildings and a free strip for the track.
- **SC-003**: Every robot that joined a city in a run of 40 days came off an intercity train; none appeared elsewhere.
- **SC-004**: A town's population after 120 days is within 10% of what the same town reached before this feature, on average over seeds 1 to 20.
- **SC-005**: City Hall pays its clerks through a 40 day run at 10000 robots without falling into lasting debt, and money adds up every day.
- **SC-006**: The clock tower is visible above the homes round it from every edge of a full-size city in clear weather.
- **SC-007**: On a dry day robots without money visit the square, and in the heaviest rain there are at most half as many visitors as in dry weather at the same hour.
- **SC-008**: On all of seeds 1 to 20 where a town's metro serves the centre, its lines pass the square under ground, and no ramp cuts a street crossing.
- **SC-009**: The project's limits on frames a second, simulation speed and memory still hold.

## Assumptions

- Full-size generated cities get the same centre. There, the two other sides of the square hold ordinary buildings.
- The centre is there from the first day at no cost to City Hall; only wages are new.
- Only newcomers use intercity trains in this version. Nobody leaves the city by train, and there is no goods traffic.
- A performer plays in its own free time; it is not a job.
- The tower stands about 122 m tall, against about 99 m for the tallest homes the default settings allow. A user who raises the limit on floors may get homes that hide it.
- The station, the train and the monument are modelled for this game, so there are no licence questions.
- The steps can be built and released one after another in the order of the build: the square and its land, City Hall, the station with its trains, life on the square, the underground metro.

## Out of Scope

- Market stalls, protests outside City Hall, pickpockets and patrols on the square: later features.
- Robots visiting City Hall to claim support or register a business.
- Elections, a mayor or a city council.
- Robots travelling to other cities.
- Underground metro anywhere but the centre.
- Underground intercity tracks.
