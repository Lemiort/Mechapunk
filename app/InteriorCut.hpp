#pragma once

// The cutaway (task S6, step S6b): the re-plan of an opened building and the
// lab's cut of its interior kit. The view draws the interior exactly the way
// the sim cut it: the plan the building's rooms stand in, the pieces of the
// kit built from it, and the cut - whole floors below the open one, the open
// one cut at the lab's height with its furniture whole, nothing above it.
//
// The re-plan reads the same inputs `raiseFloor` (Construction.cpp) and
// generation (CityBuildings.cpp) read: the building at its target height,
// the demand each floor was cut with (the building's own record for a raised
// habitat, the generation demand for a generated one), the dorm override a
// dormitory site gets, and - for a workplace - the workplace's own plan
// parameters. The cut mirrors `BuildingLab::Regenerate` (BuildingLab.cpp)
// rule for rule; the tests in tests/InteriorCutTests.cpp hold both together.
//
// Geometry only, no renderer: the layout library owns it, as it owns the
// plans the cut is of.

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include "BuildingKit.hpp"
#include "KitLook.hpp"
#include "LabInterior.hpp"
#include "mechapunk/sim/City.hpp"
#include "mechapunk/sim/Construction.hpp"
#include "mechapunk/sim/architect/LabPlan.hpp"
#include "mechapunk/sim/architect/PlanRooms.hpp"

namespace mechapunk {

// The lab's cut height above the open floor's slab (meters): the top of a
// door. BuildingLab.cpp keeps its own copy (kCutHeight); they must agree.
inline constexpr float kLabCutHeight = 1.3F;

// One read of a building's interior: the params it was read with, the plan
// they cut, and the pieces `BuildInterior` built from that plan, shifted by
// the lot's half-extents the way `GenerateBuilding` centres them
// (BuildingKit.cpp). A piece's y is absolute: the floor is baked in.
struct InteriorRead {
    KitParams params;
    LabInterior interior;
    std::vector<KitPiece> pieces;
};

// The building re-planned at its target height: `floors + daysLeft` while
// its project stands, `floors` once it does not - the height is invariant
// through the build (a night adds one floor and drops one day,
// `raiseFloor`), so the re-plan stands at the very height the cut read. A
// habitat reads once per distinct demand its floors were cut with
// (`Building::floorDemand`, sorted by floor; a generated building's single
// read is `sim::city_build::kHabitatDemand`); a workplace reads once.
// `floorRead` names, per standing floor, the read that floor's plan was cut
// with; a floor with no recorded demand - the site office of a rising site -
// takes the read of the lowest recorded floor.
struct InteriorReplan {
    std::uint32_t target{};
    std::vector<InteriorRead> reads;
    std::vector<std::size_t> floorRead;
};

// Re-plans `building`'s interior the way the sim cut it. `projects` is the
// world's projects sorted by building id (`WorldFrame::projects`): while the
// building's project stands, its target height is `floors + daysLeft`,
// otherwise `floors`.
// `withPieces` false reads the plans alone, no pieces built: what the ways
// of a building that is not open need (task S6, step S6f).
[[nodiscard]] InteriorReplan ReplanInterior(const sim::Building& building,
                                            std::span<const sim::Project> projects,
                                            bool withPieces = true);

// The pieces cut the way the lab cuts the open floor (BuildingLab.cpp's
// `Regenerate`): floors under the open one whole, the open one cut at
// `kLabCutHeight` above its slab with its furniture whole, nothing above.
// An ornament with a loaded mesh (`meshes`) is never cut: it goes with its
// floor, but the open floor keeps its furniture.
[[nodiscard]] std::vector<KitPiece> CutPieces(std::span<const KitPiece> pieces,
                                              std::uint32_t open, const KitParams& params,
                                              const KitMeshes& meshes);

// The rectangle of the `unit`th unit of `floor` in the re-planned plan, in
// lot meters centred on the lot - the same subtraction `GenerateBuilding`
// applies to its pieces. Default-constructed when the floor holds no plan
// (a workplace's machine floor) or the unit is past the floor's units.
[[nodiscard]] LabRect UnitRectOf(const InteriorReplan& replan, std::uint32_t floor,
                                 std::uint32_t unit);

// The floor plan `floor` was read with in `replan`, or null where the read
// holds none (a workplace's machine floor) or the floor is past the read.
[[nodiscard]] const LabFloorPlan* FloorPlanOf(const InteriorReplan& replan, std::uint32_t floor);

}  // namespace mechapunk
