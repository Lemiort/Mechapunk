# Data Model: Intercity Cars, One Camera Row and Speed

Nothing here is saved.

## TrainCar (`app/Selection.hpp`)

- `line`: a metro line, or `kIntercityLine`.
- `train`: of the line, or of the day for the intercity.
- `car`: 0 or 1; for the intercity 0 to 3, 0 nearest the buffers.

## Selection (`app/Selection.hpp`)

- A car may be selected together with the open station it stands in; Esc then lets the car go first.

## CarBox (`app/TrainPose.hpp`)

- `low`, `high`: what a click meets, in the car's own axes, in meters.

## IntercityFacts (`app/TrainLists.hpp`)

- `doing`: expected, arriving, standing, leaving or gone.
- `platform`: 0 east, 1 west. `arrives`, `leaves`: minutes of the day.
