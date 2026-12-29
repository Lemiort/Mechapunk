// One floor of a site going up: `World::RaiseFloor` raises the floor above
// those standing of a Build site, read off the architect's plan at the height
// the site will reach - a habitat's homes (S5b) and a workplace's workspaces
// (S5c) alike. Moved out of `World::ReviewConstruction` (Construction.cpp) to
// make room (task X, step X5a); the logic is unchanged.

#include <array>
#include <cstddef>
#include <cstdint>
#include <format>
#include <utility>
#include <vector>

#include "ConstructionRules.hpp"
#include "ConstructionVenues.hpp"
#include "mechapunk/sim/City.hpp"
#include "mechapunk/sim/Construction.hpp"
#include "mechapunk/sim/World.hpp"
#include "mechapunk/sim/architect/BuildingPlan.hpp"
#include "mechapunk/sim/architect/PlanRooms.hpp"

namespace mechapunk::sim {
using namespace construction;

void World::RaiseFloor(Building& building, Project& project) {
    const std::uint32_t floor = building.floors;
    // The height the site will reach: the floors standing plus the
    // nights it has left, one floor a night.
    const std::uint32_t floors = building.floors + project.daysLeft;
    building.floors += 1;
    ++project.floorsDone;
    if (IsSpecial(building.style)) {
        return;  // Its rooms come on the last night, all at once.
    }
    if (building.kind == BuildingKind::Habitat) {
        // The homes of the floor read off the architect's plan at the
        // height the site will reach, the way generation reads them
        // (S5b): the plan is read of the building as it will stand, a
        // copy at the target height, since `PlanParamsOf` reads the
        // floors. A rising dormitory keeps `StyleOf`'s style (task S5a),
        // so its read is forced to the lab's dorm the way generation
        // forces it. The demand is `HomeDemand()`, which a dorm's plan
        // ignores.
        Building target = building;
        target.floors = floors;
        const std::array<std::uint16_t, 4> demand = HomeDemand();
        // The night's very read goes on the building with the floor it cut
        // (task S6, step S6a), before a room of the plan is pushed; a site
        // rising the same night records its own read, and a dormitory's
        // plan ignores the demand just the same.
        // REQ-133
        building.floorDemand.push_back({.floor = floor, .demand = demand});
        KitParams plan = HabitatPlanParams(target, demand);
        if (IsDormitorySite(building)) {
            plan.style = LabStyle::Dorm;
            plan = Clamped(plan);
        }
        const LabInterior interior = PlanInterior(plan);
        // Only the floor being raised is kept of the plan's rooms - the
        // floors below stand and the ones above are not yet raised - and
        // they belong to the site's owner, as the old rule's rooms did.
        // The ground floor's shop units are ignored: a site keeps its
        // ground floor for its office alone.
        std::vector<Room> homes;
        std::vector<std::uint32_t> shopUnits;
        RoomsOfPlan(target, interior,
                    static_cast<std::uint32_t>(state_.settings.construction.baseRent),
                    static_cast<std::uint32_t>(state_.settings.city.dormRent),
                    state_.ids, homes, shopUnits);
        for (Room& home : homes) {
            if (home.floor == floor) {
                home.owner = project.owner;
                building.rooms.push_back(std::move(home));
            }
        }
    } else {
        // The workspaces of the floor read off the architect's plan at
        // the height the site will reach, the way the habitat branch
        // reads its homes (S5c): a copy at the target height, since
        // `WorkplacePlanParams` reads the floors. Only the floor being
        // raised is kept, owned by the site's owner; the floor's open
        // zones are the workspaces, their area over the desk area their
        // places, cut to the frames the view draws (`WorkspaceRoomsOfFloor`).
        Building target = building;
        target.floors = floors;
        const LabInterior interior = PlanInterior(WorkplacePlanParams(target));
        std::uint32_t named = 0;
        for (const Room& room : building.rooms) {
            if (room.kind == RoomKind::Workspace) {
                ++named;
            }
        }
        // The plan holds only floors with rooms, each naming its floor;
        // the floor being raised may be absent (a machine floor holds none).
        for (const LabFloorPlan& plan : interior.floors) {
            if (plan.floor != floor) {
                continue;
            }
            for (const std::size_t zone : WorkspaceRoomsOfFloor(target, plan)) {
                building.rooms.push_back({
                    .id = state_.ids.Allocate(),
                    .name = std::format("Work Floor {}", ++named),
                    .kind = RoomKind::Workspace,
                    .floor = floor,
                    .capacity = WorkspaceCapacity(plan.units[zone],
                                                  static_cast<std::uint32_t>(
                                                      state_.settings.city.deskAreaSquareMeters)),
                    .owner = project.owner,
                });
            }
            break;
        }
    }
}

}  // namespace mechapunk::sim
