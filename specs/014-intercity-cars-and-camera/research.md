# Research: Intercity Cars, One Camera Row and Speed

## R1 One kind of selected car

- **Decision**: `TrainCar.line` is `kIntercityLine` for the intercity train, `train` the day's train and `car` counts from the buffers.
- **Rationale**: clicks, outline, links, Esc and the camera then need no second path.
- **Alternatives**: a variant or a second optional in `Selection`; each rule would be written twice.

## R2 The car that keeps its number

- **Decision**: the drawn poses go from front to back of the way the train runs, so a leaving train's are counted from the other end.
- **Rationale**: it comes in to the buffers and leaves without turning round.

## R3 Speed

- **Decision**: a walk knows its length and minutes, so its speed is exact. A car, and a robot carried by one, is taken from where it is drawn a moment before and after.
- **Rationale**: the simulation stores no speeds, and where one step joins the next a difference alone would jump.
- **Alternatives**: the timetable's line speed; it knows nothing of braking, depots and tail tracks.

## R4 The camera

- **Decision**: one flag, the lock, for the selected robot or car; "Look at" only sets a jump for the next picture.
- **Rationale**: it replaces a flag for robots and a remembered car for trains, which had drifted apart.

## R5 Measured (2027-01-01)

- **Clicks (SC-001)**: four cities of 10,000 robots, every intercity car every 0.37 minutes a train is in the city, from nearly straight above: 5,765 of 5,769 met their car and outlined it. The other four are one car at the same minute, its middle at the tunnel's mouth, under the portal.
- **The same car (SC-003)**: in steps of 0.01 minutes through a day no car moves more than 7.3 m; cars are 18 to 21 m long.
- **Speed shown (SC-002)**: against the drawn movement over 0.008 minutes, 1,271 of 1,278 samples of robots on their way and 161 of 165 of metro cars agree within 1 km/h; the worst is 5 km/h off, where one step of a way passes into the next. **Speed of the game (SC-004)**: not measured; another program had the graphics card at 99%. With nothing selected the picture is made as before but for four boxes kept for clicks.
- **Values**: trains do 30 km/h of game time between stations, robots on foot about 5.
