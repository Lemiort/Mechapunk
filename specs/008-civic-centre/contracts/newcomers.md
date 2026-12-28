# Contract: newcomers

## The night

`AgeRobots` decides how many come, as today. `AddNewcomer` becomes two halves:

1. **Expect** (midnight): every draw of today, in today's order; the result goes to `expected`. Newcomers are spread over the trains of the coming day in turn, so ids and trains rise together. A train takes as many as it has places; those left over take the trains of the next day, in the same order, and keep their homes.
2. **Admit** (the minute the train opens its doors): the robot joins `robots`, its home gets its kit, it is dressed, its credits are created with `ChangeMoney`, `Arrived` is sent, and it walks home.

## Who must count the held homes and jobs

| Place | Asks |
| --- | --- |
| `FreeDormBed`, `RoomForNewcomer`, the choice of a home (`LifeCycle.cpp`) | is a home free |
| `StaffCounts` (`Careers.cpp`) | is a place at work free |
| `CareersHomes.cpp` | homes to move to |
| `Property.cpp` | homes to buy or let |
| `ConstructionDemolition.cpp` | tenants to move out: a held home is moved like a tenant |
| `EconomyStatistics.cpp` | vacant homes |
| `CountMarketHomes` (`HousingDemand.cpp`): rents, what new habitats are asked to build, redevelopments | market homes that stand empty |
| `Units.cpp`, and every other place that lays staff off | a held job in a room that closes is dropped: the newcomer comes without one and looks for work like any robot. Units close later in the very midnight that chooses newcomers |
| `CountResidents` | no: they do not live there yet |

One function gives the held homes; a test fails for each place that ignores it.

## The route

`Alight` begins with the minute the train stops; its first `kIntercityDoorMinutes` the newcomer stays seated, until the doors are open.

```
Alight (place in the car -> door -> platform -> stairs -> hall)
Indoors (hall -> street)   ... then as any route: Street, StationStairs, Wait, Ride, ...
```

`Alight` uses the fields `car`, `place`, `alightDoor` and `room`. It is only ever the first step, and only for a robot that comes off an intercity train. `Continuous` holds for the whole route.
