# Research: Crowds in Their Place

Read from the code on 2027-01-02. Nothing was measured.

## R1. Why workers lie in beds

- **Found**: `FormOf` (app/FloorRooms.cpp) gives a hospital bed, a bed and a single bed the pose `Lying` in every room. A ward is a workspace furnished with beds and a plant, so its workers get the beds.
- **Decision**: in a workspace each of the three gives a standing place before its front, facing it (`SpotForm::before`), as a workbench does. Other rooms keep the pose.
- **Rejected**: places along both sides of a bed. Beds stand 2.3 m apart in rows, so it would work, but it needs a new kind of place for little gain.
- **To check**: whether the bunks of a precinct's cells are in its officers' rooms; the same rule covers them.

## R2. Why robots overlap at the lift

- **Found**: `LiftShaft::Door()` (app/LiftShafts.hpp) is one point 0.7 m before the doors. Every robot of an `Elevator` step walks to it and waits there (`RobotPosition`, app/CityRoutes.cpp). Places in the car are booked by the simulation (`RouteStep::place`) only when the robot gets in.
- **Decision**: the view keeps the places. `LiftQueue` maps building, floor and car to who stands where. A robot takes the lowest free place when its wait starts and keeps it until it steps in. Places lie in rows to both sides of the doors, the middle left free, tested against the walls and furniture of the plan.
- **Rejected**: the place by rank in the queue, for everybody would shift when one gets in; the place by robot id, for two could draw the same; places in the simulation, for that changes saves and nothing there needs them.

## R3. Where the rush hour's time may go

- **Found**: `CityView::Submit` calls `RobotPosition` for every walking robot of the city in each picture. That builds the points of its step anew (`StepPoints`, which also builds the step before), its streets and its lifts. Robots in closed buildings are dropped only afterwards; robots behind the camera are not dropped there at all.
- **Found**: `RobotCast` hands on every robot outdoors. The engine then culls them on the graphics card, for the camera and for up to four layers of the sun's shadows.
- **Found**: the speed check changes only the light between noon and night. Its robots stand as they were when the city was saved, at 08:00, and there are 10,000 of them. It has never timed a rush.
- **Decision**: measure first, on a city made for it. Then, in this order and only as far as the limit needs:
  1. Keep the points of a robot's step while the step lasts, instead of building them for each picture.
  2. Leave out a robot whose whole step is out of sight and casts no shadow into sight, by a box round its points.
  3. Place robots that are a few pixels high every few pictures, in turns by id.
- **Rejected for now**: work on several processor threads, which needs the view's caches made safe first; fewer shadow layers or lower SSR quality, which change the picture.
- **Reflections**: one pass over the picture, whatever the number of robots. The measurement has a case without them, so this is settled too.

## R3a. Measured (2027-01-02)

The user's city, day 1128 at 06:30: 22,987 robots, 8,310 walking; 1600x900,
milliseconds a picture (`mechapunk-building-trial --parts u`).

| Case | Whole city | District | Low | Street |
| --- | ---: | ---: | ---: | ---: |
| As the game draws it | 84 | 98 | 104 | 105 |
| Nobody walking | 16 | 28 | 27 | 26 |
| Walkers placed, not handed on | 81 | 93 | 92 | 91 |
| No sun shadows | 80 | 80 | 81 | 80 |
| No reflections | 84 | 97 | 104 | 104 |

- **Walking robots are the cause.** Placing them takes 68 ms of processor
  time in every view, about 8 µs a walker. Handing them on takes 2 to 3 ms.
- Their drawing adds up to 11 ms of graphics card time, most of it shadows.
- A new city of 23,000 robots had only 764 walking at 06:30: the rush hour
  of a grown city cannot be made from a seed alone.

After keeping walks and placing far robots less often (the same city):

| Case | Whole city | District | Low | Street |
| --- | ---: | ---: | ---: | ---: |
| As the game draws it | 28 | 43 | 48 | 47 |
| Nobody walking | 17 | 31 | 30 | 30 |
| No sun shadows | 22 | 21 | 21 | 20 |

- Placing takes 10 ms, 2 of them with nobody walking.
- Checked on this city: 4.7 million kept walks equal walks built anew; 788,000
  riders placed directly stand where the long way put them; 99.7% of carried
  robots are within 4 m of where they would have been placed.
- **The limit is not met** in three views. The sun's shadows of the city cost
  about 20 ms, walkers or none, and the shadow map's size makes no difference:
  it is the geometry drawn four times. Cheaper shadows are work in NEE.

## R4. How to step aside

- **Decision**: a shift worked out from the robots near by and nothing else: to the right of its way, growing smoothly as another comes within about 1.2 m, at most 0.35 m, zero when alone. With no memory there is nothing to jump or to get out of step at high game speeds. Two that walk the same way are parted by id.
- **Where**: only robots within about 60 m of the camera, found through a grid of cells, and only on pavements, the square and in corridors. None on stairs, in lifts, on trains, in doorways, or where the shifted place is in a wall or a piece of furniture.
- **Rejected**: real collisions or forces with memory. They make robots late or make them jump, which the simulation and the rule against teleporting forbid.
