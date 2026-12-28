# Data Model: Civic Centre

Everything under "Saved" is part of `WorldState`. Each step that changes it bumps the save version and replaces the fixture; older saves are not supported (guide, rule 3).

## Saved

### CityCentre (`City::centre`, optional)

| Field | Meaning |
| --- | --- |
| square, cityHall, station | the ids of the three buildings; none until their step raises them |
| corners | the four nodes round the square: north-west, north-east, south-west, south-east |
| interchange | the south-west corner, where the metro stops |
| strip | the land kept free for the intercity track |

- None in hand-built test cities and grids smaller than 4 x 4: all rules of the centre then do nothing.
- North is City Hall's side, south the station's, in every city.
- Valid when: the corners are nodes joined by four streets; the square's lot fills the block; City Hall and the station face it from north and south; no lot touches the strip.

### Building, Room

- `BuildingKind::Civic`; `BuildingStyle::CityHall`, `CentralStation`, `Square` (before `Dorm`).
- `RoomKind::CivicOffice` (clerks), `StationHall` (where newcomers come in), `Square` (visitors).
- All are owned by City Hall. They are never sold, closed, let or taken down.

### IntercityLine (`City::intercity`, optional)

| Field | Meaning |
| --- | --- |
| track | a `Guideway` of its own: two tracks, a switch, two platforms |
| platformMeters | 80 |

Valid when it is straight, level at 14 m, ends in the station and lies in the strip.

### Newcomer (`WorldState::expected`, in the order of their ids)

| Field | Meaning |
| --- | --- |
| robot | the whole robot as it will be: id, name, home, job, needs, age |
| credits | what it brings; not money of the city until it arrives (not `Robot::savings`, which is what the bank owes) |
| day, train | the train it comes on |
| car, place | its place in it |

- Its home is a free apartment, its job, if it has one, is a free place in a room that is still a workplace, its id is in use nowhere else, and its day is today or later (one who missed its train because the timetable changed is seated again at midnight).
- **States**: chosen (midnight) -> aboard (its train runs) -> arrived (doors open: moves to `robots`, its credits created, on the way home).

### Performance (`WorldState::performance`, optional)

| Field | Meaning |
| --- | --- |
| performer | a robot visiting the square |
| startedAt, endsAt | minutes |
| tips | credits received so far |

- **States**: none -> playing (dry evening, a visitor is picked) -> none (time is up, rain starts, or the performer has to leave).

### Settings (new groups)

| Setting | Default | Least | Most |
| --- | --- | --- | --- |
| `civic.robotsPerClerk` | 100 | 10 | 10000 |
| `civic.minClerks` | 2 | 0 | 20 |
| `civic.clerkWage` (credits a shift) | 110 | 10 | 1000 |
| `intercity.trainsPerDay` | 6 | 1 | 24 |
| `intercity.firstArrivalMinute` | 420 (7:00) | 240 | 1200 |
| `intercity.minutesBetween` | 180 | 60 | 720 |
| `intercity.standMinutes` | 20 | 5 | 45 |
| `square.rainPercent` (what is left of the square's effects in the heaviest rain) | 25 | 0 | 100 |
| `square.performFromMinute` | 1080 (18:00) | 0 | 1439 |
| `square.performToMinute` | 1320 (22:00) | 1 | 1440 |
| `square.performStartPercent` (chance every ten minutes that a visitor begins) | 25 | 0 | 100 |
| `square.performMinutes` | 60 | 10 | 240 |
| `square.musicFunPercent` (fun of listening, as a share of the fun of a cinema) | 50 | 0 | 200 |
| `square.tipPercent` | 30 | 0 | 100 |
| `square.maxTip` | 3 | 0 | 100 |
| `city.seedGridSize` (was 3, from 3) | 4 | 4 | 9 |

- `performFromMinute` is not after `performToMinute` (a line in `kPairs`).
- A train that could not be gone from the city before midnight does not run that day; by the ranges the first one always runs.

## Not saved

- **Track heights**: `DeckAt(city, node, along)`, pure (contracts/centre-geometry.md). The laid track saves its own points.
- **Intercity timetable**: from the settings and the length of the track.
- **Held homes and jobs**: counted from `expected`.
- **Tunnel mouth, tunnels, clock hands, spots on the square**: view only.

## Events

No new ones: trains, performances and tips are read from the state. `Arrived` stays and is sent when the newcomer gets off.
