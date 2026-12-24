# Research: Simulation Speed

Findings from the code as of `master` at `8aded2f`, a sampling profile, and a throwaway prototype of R2 to R7 measured on 2026-12-24. Numbers are for seed 1.

## R1. Measuring on a PC whose speed varies

- **Finding**: the same build took between 5.3 and 6.8 s for the same three days; city generation, which nothing touched, moved from 17 to 24 s.
- **Decision**: a step's before and after are measured in one session, alternating, three runs each, and the best of each is recorded. Automated checks count work, never time.
- **Alternative**: a time limit in ctest - it would fail on a busy machine and pass on a fast one.

## R2. Finding the next train

- **Finding**: `Timetable::Ride` starts looking as far back as the latest run of the day was ever late. Once a line has five trains, two of its runs are about 590 minutes late, and a lookup examines 185 runs instead of 1.8.
- **Decision**: per stop, keep the running maximum of the runs' arrivals, in run order. It only rises, so a binary search gives the first run that is at the stop at or after the wanted minute, however late some runs are. The rest of the function stays, starting from that run. Runs that start after service ends do not raise the maximum.
- **Result**: days 4 to 6 fell from 62.8 to 31.2 s.
- **Alternative**: cap the lateness looked back over - it changes answers when a run really is that late.

## R3. Remembering rides

- **Finding**: `Metro::Route` depends only on two stations, a whole minute and the metro. Robots ending a shift together ask the same thing thousands of times.
- **Decision**: a table of 65,536 answers (2 MB), one place per question, checked against the full question; a new question overwrites. It belongs to one timetable: `Metro` hands out the shared pointer to its timetable, the table keeps it, and empties itself when the metro's is another. Keeping the pointer alive means an address can never be mistaken for a new timetable.
- **Rationale**: a table per station pair and minute grew with the square of the stations, against FR-019. The fixed one stayed identical and fast at 10,000, 30,000 and in the town.
- **Result**: 31.2 to 9.3 s.
- **Alternative**: a hash map - grows without limit unless it is swept.

## R4. An outing's fixed parts

- **Decision**: `Decide` passes the rooms it already holds to `PlanTrip` instead of ids to look up again; it asks whether a venue is open on arrival before planning the way home; the minutes between floors come from a small table made for the city's navigation settings and remade when they differ.
- **Why it is safe**: the skipped trip draws no random number and changes nothing. The whim is drawn only for venues that pass every test, as today.
- **Watch**: the prototype's floor table was shared by the whole process. The real one belongs to the world, or two cities in one run could use each other's (spec, Edge Cases).
- **Result**: 9.3 to 7.7 s.

## R5. The town's night

- **Finding**: 40% of midnight was `DepotTrackFits`. For every candidate node it lays a depot in a copy of the city, and `Lay` builds the whole day's timetable of every line only to read how many trains one line has. That number needs the line's profile alone.
- **Decision**: `Timetable::TrainsFor(guideway, line)` builds the one profile. `PlanNetwork` works out once which blocks each track segment runs along and passes that to the checks that ask.
- **Result**: with R6, midnight's mean fell from 0.34 to 0.15 s and its worst from 1.40 to 0.39 s, in a slow session.
- **What remains**: laying real track when the metro grows, one new timetable then, and construction. A night without a change to the metro builds no timetable.
- **Alternative**: remember which depots did not fit - needs a list of everything that could change the answer.

## R6. Homes and jobs at midnight

- **Finding**: `ReviewHomes` was 96% of midnight at 30,000 robots: for each robot in a dorm it goes through every apartment. `ReviewJobs` builds the full list of openings for each robot out of work.
- **Decision, homes**: one list of free homes on the market and one of free dorm rooms, dearest first, equal rents in the order the city lists them. The dearest home a robot can pay for is found by binary search, the cheapest at the end. A move takes a home off the list and may put one back. Today's rule, the first of the best in city order, is kept by the order among equals.
- **Decision, jobs**: a robot's openings depend on it only through its shift slot, so robots of one slot share a list, made again when a job fills. The number of slots must be a multiple of every venue kind's shifts; a test holds that.
- **Watch**: rents must not change during the review. They are set by `SetPrices`, later in the night.
- **Result**: midnight at 30,000 robots from 5.5 to 0.24 s, at 10,000 from 0.65 to 0.04 s.

## R7. Publishing on demand

- **Finding**: `SimulationHost::Step` copies every robot into a frame each game minute, 0.9 ms at 10,000 robots. The game reads one frame per picture.
- **Decision**: reading a frame asks for the next one; a step publishes only when one has been asked for. At speeds where a minute lasts longer than a picture every minute is asked for, so all are shown.
- **Pause, step and change of speed**: the last minutes before a pause may be unpublished, and at x1 the next step is a real minute away. So the host remembers that a flush is due; once the worker reports it is paused, the main thread publishes, as `Save` reads the world today, and lets it run on if it was running. Nothing waits: it is looked at once a picture.
- **No jumps**: the drawn time is held to at most one minute past the frame shown, as it is today by construction.
- **Watch**: `Publish` copies bonds, memories, the economy and gangs only when the minute divides by ten. With minutes left out that would hardly ever be true and the panels would go stale. They are copied when the ten minutes they were copied in are over, and always on a flush. The prototype did not do this, so its numbers for this step are slightly flattering.
- **Watch**: while the host pauses the worker for a flush, `IsPaused` keeps answering what the player chose, or the pause box and the pause menu would take the host's own pause for theirs.
- **Events**: robots' histories are recorded per event in `Record`, not per frame, and stay complete.
- **Result**: with the real host and a 60 Hz reader at full speed, a week at 10,000 robots fell from 30.1 to 20.7 s, 615 frames instead of 10,081. At x10000 both keep up, once R2 to R6 are in.
- **Alternative**: publish by a timer in the worker - can miss the last minute in the same way and guesses the picture rate.

## R8. Weighing a venue

- **Finding**: after R2 to R6, `Decide` is 94% of a 30,000 robot day outside midnight, over half of it in `PlanTrip`, much of that fetching the distance tree of each venue's street corner. Streets run both ways, so the way from a venue home is as long as the way back.
- **Decision**: try two trees per outing, from where the robot is and from its home, and a row per venue with its corner, floor and indoor minutes. Price, guests and places taken are read where they live now, so they are always current (FR-009). Not prototyped; the plan's stop rule applies.
- **Not chosen**: splitting `Robot` into columns. The nightly and per minute passes over robots cost under 0.1 ms at 10,000.

## R9. Room in the files

- **Finding**: `World.hpp` is at 9,981 of 10,000 tokens and sits in most simulation modules; `construction-demolition` has 14 tokens left, `construction-workplace-redevelopment` 81 and `money` 93.
- **Decision**: `Trip`, `ScaledForLegs` and the fare move to `Trip.hpp`, which pays for the new members. `World.hpp` includes it, so no other file changes. `Timetable.cpp` gives up its queries to `TimetableQueries.cpp` in a commit of its own, a pure move.

## R10. Not in this feature

- The 590 minute late runs: a separate bug report. Correcting them changes futures.
- Creating big cities: 76% of it at 30,000 robots is `FoundEconomy`; the first candidate when 100,000 robots are wanted.
- Robots that weigh only nearby venues, several cores, a compact save: needed on the way to 10 million robots, all outside FR-001 or the save format.
