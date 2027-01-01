# Data Model: Visible Shopping and Opened Boxes

Nothing here is saved.

- `RobotOutfit` (`app/RobotCast.hpp`): `uniform`, `bag`; from a `RobotFrame` by `OutfitOf`.
- `CarriedBag` (`app/RobotCast.hpp`): `position` of the middle of its bottom, `yawDegrees`, `scale`.
- `RoomPlan.sought` (`app/Interior.hpp`): so many first spots guests take before others; 0 but in shops.
- `PlacedCarton.open` (`app/CartonShelves.hpp`): things left in a begun box, 1 to 9; 0 in a closed one.
- `StoreCounts` (`app/SimulationHost.hpp`): `warehouses` by building, `rooms` by room. `WorldFrame.opened` is that of `WorldFrame.openedBuilding`.
