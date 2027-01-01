# Research: Metro Cars You Can Select

## R1 The same car after a turn

- **Decision**: number the two cars by the end that leads when the train leaves its depot. The car ahead now is found from how many reversals of the line's cycle the train has passed.
- **Rationale**: the view numbers cars by the way the train is driven, so index 1 becomes the other car when the train turns. A cycle has an even number of reversals, so the count starts again with each run. On some lines the depot's track reaches the first platform against the way the runs start; those trains start with the other car ahead. Going into the depot the train is driven from its other end.
- **Alternatives considered**: remembering the last frame's car and following it: breaks when the game jumps in time or the train was out of sight.

## R2 What a click hits

- **Decision**: a box 2.9 m wide, 4 m high and 13 m long on the car's own axes, met by the ray in the car's frame.
- **Rationale**: the car's models fit it (`tests/MetroModelTests.cpp`). An upright box would be far too big on a diagonal or a climb.

## R3 Robots behind the glass

- **Decision**: a robot within a car is meant only when that car is already selected.
- **Rationale**: a full train has up to 40 robots a car, so otherwise hardly a click would reach the car. The page lists every rider as well.

## R4 The outline

- **Decision**: draw all the car's models, its glass too so that no line goes round a window, into the mask of `SelectionOutline` with the renderer's ordinary mesh path.
- **Rationale**: same line, same colour, same hiding behind buildings; no engine change.
- **Alternatives considered**: a box of lines as for rooms: the user asked for an outline.

## R5 The facts of the page

- **Decision**: read `Metro::TrainAt`, the timetable's run and its stops for the train; read riders from the `Ride` step of each robot's booked route at the minute the picture shows.
- **Rationale**: the view draws riders from the same steps, so page and picture agree.

## R6 Measured (2027-01-01)

- **Clicks (SC-001)**: four cities of 10,000 robots, 13 moments of a day, a slanting ray at every car above ground: 1,225 of 1,266 clicks met their car. In the other 41 a building (38) or another car (3) is met first. In city 1 all nine such cars were met straight from above. Of 41 cars in the tunnel, 3 are met from above, in the open cut (two cities).
- **The same car (SC-002)**: in steps of 0.005 minutes through a day no car moves more than 3.2 m, so none leaps to the other end of its train (13 m).
- **Speed (SC-004)**: old and new version timed in turn in city 1 with another program on the graphics card: street at noon 18.2 and 18.5 ms before, 20.2 and 18.0 ms after. `speed_check.py` needs the PC idle and was not passed that day. The time of a picture with a car selected was not measured.
- **Limit**: on a line without laid depot track the view draws the way out by itself. The one such line in the test cities keeps its cars; another shape could swap their numbers as the train starts.
