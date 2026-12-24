# Data Model: Simulation Speed

Nothing here is saved. Everything is rebuilt from the city, and none of it may decide an outcome: with all of it emptied at any moment the city's future is the same.

## Peak arrivals (in the timetable, per line and stop)

| Field | Meaning |
| --- | --- |
| peak[run] | The latest arrival at the stop of any run up to and including this one, in the timetable's run order. Runs starting after service ends leave it as it was. |

Rule: never falls from one run to the next. Lifetime: the timetable's. A ride found also says how many runs were looked at (`examined`), read by tests only.

## Ride memory (one per world)

| Field | Meaning |
| --- | --- |
| timetable | The timetable the answers are from, kept alive |
| places | 65,536 fixed places of 32 bytes |
| place: from, to, minute | The question, compared in full |
| place: found, off, via | The answer: whether there is a ride, the minute it is over, where it changes |
| searches | Questions that had to be searched; read by tests |

| State | Event | Result |
| --- | --- | --- |
| Any | The metro answers from another timetable | All places emptied, new timetable kept |
| Place holds the question | Asked | Answer returned |
| Place empty or holds another | Asked | Searched, stored over it |

## Floor minutes (one per world)

Minutes between floors by building height and floors changed, with the navigation settings they were made for; made again when the city's settings differ.

## Track marks (for one planning call)

For each track segment, the street blocks it runs along. Valid only while the guideway and streets are unchanged, so it is made inside `PlanNetwork` and passed on, never kept.

## Free homes (for one night's review)

| Field | Meaning |
| --- | --- |
| market, dorms | Free homes, dearest first, then in the city's order |
| home: rent, order, room | Its rent tonight, its place among the city's apartments, the room |

Rules: a home is listed when nobody lives in it and its building is not going up. A move takes the new home off; it lists the old one only when no flatmate stays.

## Openings (for one night's review)

One list of open jobs per shift slot, with its first crew room; thrown away when a job fills.

## Publishing (simulation host)

| State | Event | Next | Effect |
| --- | --- | --- | --- |
| Shown | A minute passes | Behind | none |
| Shown or Behind | The game reads a frame | Asked | returns the latest frame |
| Asked | A minute passes | Shown | publish it |
| Behind or Asked | Pause, or change of speed | Flush due | ask the worker to pause |
| Flush due | The worker reports it is paused, seen once a picture | Shown | publish the current minute; run on if it was running |
| Behind | The game reads a frame while paused, or at a speed where a minute lasts a tenth of a second or more (no pictures were drawn for a while) | Asked | publish the current minute first |

Bonds, memories, the economy and gangs are shared by the frames of the same ten minutes: copied when a frame is published in other ten minutes than the last copy, and always on a flush.

The first frame is published when the host is made. A single step is asked for, so it is always published.

## Speed report

See [contracts/speed-report.md](./contracts/speed-report.md).
