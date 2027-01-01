# Research: Visible Shopping and Opened Boxes

## R1 The bag

- **Decision**: a prop of plain boxes that hangs upright from the fist. The fist's way through each clip is sampled 30 times a second when the clips load.
- **Rationale**: the poses are only on the graphics card; a few hundred points are cheap, and a bag hangs straight whatever the arm does.
- **Alternatives**: a garment bound to the hand, which would tilt with it and need a new version of the 200 MB model; reading poses back from the card, which stalls it.

## R2 Who carries one

- **Decision**: whoever holds `HeldItem::Shopping` in the frame.
- **Rationale**: the simulation sets it at the purchase and clears it at home, so the view adds no rule of its own.

## R3 Places

- **Decision**: two places before each shelf, no more than the shop has guests, and `RoomPlan::sought` says guests take them first.
- **Rationale**: with the places only added, customers chose among all alike and still stood about the floor. Thinning them keeps the number of ways to work out as it was.

## R4 The open box

- **Decision**: drawn from plain boxes, a thing for each unit left; the last box of a kind with nothing on top.
- **Rationale**: at most one of a kind a place, so no new model is worth it.

## R5 Goods of this minute

- **Decision**: the opened building alone is counted for every frame, by the same function as the count of all every ten minutes.
- **Rationale**: counting all rooms every minute would cost the simulation thread for what nobody sees.


## R6 Measured (2027-01-01)

- **Places (SC-001)**: every shop of three cities of 4,000 robots, in `tests/BusinessRoomsTests.cpp`.
- **A sale (SC-002)**: 25 snacks draw one thing more than 24, in `tests/ShelfGoodsTests.cpp`; the opened building's goods are the frame's, in `tests/SimulationHostTests.cpp`.
- **Speed (SC-003)**: not settled. Another game had 30 to 46% of the graphics card, and street level at noon took 15.7 to 18.0 ms with the change and 16.9 to 18.0 ms without it, timed in turn in two cities; with and without the bags it was alike too. An hour before, with the card idle, the version without it took 14.7 and 15.6 ms. No building is open in those views, so laying the boxes of an open one is not timed.
