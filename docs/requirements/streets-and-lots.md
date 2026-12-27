# Streets, land and lots

How the city lays out streets, the land grid and building lots - widths, blocks, frontages, lot sizing and placement.

REQ coverage: REQ-121..REQ-124, REQ-163..REQ-172.

## Implemented rules

- REQ-121 | A building saves its lot (lotWidth along the street, lotDepth back from it, in metres); validation refuses a lot under its style's least or over its style's most (REQ-172). | sim/include/mechapunk/sim/City.hpp, sim/src/Validation.cpp
- REQ-122 | [retired-save] Save format v69: a building's lot is saved; the oldest supported version is 69, no migration; fixture v69-city.json. | sim/src/Save.cpp, tests/SaveFixtureTests.cpp
- REQ-123 | LotFor sizes a lot: the style's least plus a share of the room up to the style's most, which may pass 32 m (REQ-172) (from an id hash and centrality); deterministic - one seed gives one lot at any floor count. | sim/include/mechapunk/sim/architect/BuildingPlan.hpp
- REQ-124 | The view stands, picks, signs and scaffolds buildings on their own lot (its centre stands half the 22 m street, a 1 m margin and half the lot from the middle of the street), not the fixed 26 x 22. | app/CityPicking.cpp, app/CityView.cpp
- REQ-163 | Streets are 22 m wide everywhere (16 m carriageway, 3 m pavements); building fronts stand on the street line, 11 m from the centre. | app/CityViewInternal.hpp, sim/include/mechapunk/sim/City.hpp
- REQ-164 | Blocks differ in size: every column and row gap is drawn independently from [blockMinMeters, blockMaxMeters]. | sim/include/mechapunk/sim/City.hpp, sim/src/City.cpp, sim/src/Streets.cpp, tests/CityStreetTests.cpp
- REQ-165 | Land between streets is a 1 m grid; a building takes a whole-metre lot rectangle fronting a street; land is derived, never saved. | sim/include/mechapunk/sim/Land.hpp
- REQ-166 | Save format v79: every building has a saved Frontage (edge from/to, side, offset); the entrance is the lot's nearer end node. | sim/include/mechapunk/sim/City.hpp, sim/include/mechapunk/sim/Land.hpp, sim/src/CityBuildings.cpp, sim/src/Land.cpp, tests/CityTests.cpp
- REQ-167 | Construction, redevelopment and depots (generated and later built) stand on free frontage found by FindFrontage on a LandMap. | sim/include/mechapunk/sim/Land.hpp, sim/include/mechapunk/sim/TrackLaying.hpp, sim/src/ConstructionSites.cpp, sim/src/MetroAuthority.cpp
- REQ-168 | The view draws buildings on their frontage lot with four facings; parks on free street-front stretches; depots on their lot. | app/CityDepots.cpp, app/CityInteriors.cpp, app/CityMassing.cpp, app/CityRobots.cpp, app/CityStatic.cpp, app/CityView.cpp, app/CityView.hpp, app/CityViewInternal.hpp
- REQ-169 | Save format v80 removes CityLot, City::lots and kCornersPerNode; corners are gone, and validation fails a building without a frontage. | sim/src/Validation.cpp
- REQ-170 | CentralityOf measures centrality in metres over the city's bounding box (one centrality; GridSizeOf is gone). | sim/include/mechapunk/sim/City.hpp, sim/src/CityPlacement.cpp, tests/CityTests.cpp
- REQ-171 | Density is the built share of street frontage (builtFrontagePercent, default 60); generation starts at 4x4 and grows until buildings fit. | sim/include/mechapunk/sim/Land.hpp, sim/include/mechapunk/sim/Settings.hpp, sim/src/City.cpp, sim/src/CityBuildings.cpp, sim/src/CityInternal.hpp, sim/src/Land.cpp, tests/CityTests.cpp, tests/LandTests.cpp
- REQ-172 | Lots are sized by each style's own LotFor rules (min/max width/depth), with no 32 m corner cap; validation checks the same range. | sim/include/mechapunk/sim/architect/BuildingPlan.hpp, sim/src/Validation.cpp, sim/src/architect/BuildingPlan.cpp, tests/BuildingPlanTests.cpp

## Pending user checks

- User to look in the game: streets, blocks, frontages, parks and depots.
