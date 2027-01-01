# Data Model: Metro Cars You Can Select

Nothing here is saved.

## Selection (`app/Selection.hpp`)

- `line`: as before; alone it means the line's page.
- `train`: a train of `line`, `UINT32_MAX` when none. Only ever set together with `line`.
- `car`: 0 or 1, only read with `train`. Car 0 leads when the train leaves its depot.

A robot, room, building, organization, gang, project or station selected by a click or a link clears the train.

## TrainCar (`app/Selection.hpp`)

`line`, `train`, `car`, as above: what a click hits and what the view outlines.

## TrainFacts (`app/TrainLists.hpp`)

- `doing`: in the depot, leaving it, entering it, at a station, running, or turning round.
- `station`: where it stands; only at a station.
- `next`: the next station and the minute it arrives; none when the train goes to its depot next or stands in it.
- `frontCar`: the number of the car ahead.

## Rider (`app/TrainLists.hpp`)

- `robot`, `place` in the car (the seats come first), `settled`: in its place, and not at the doors.
- In order of place, those at the doors last. Only robots whose ride runs at that minute.
