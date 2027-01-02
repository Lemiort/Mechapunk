// The special buildings of a growing city. See ConstructionVenues.hpp.

#include "ConstructionVenues.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

#include "CityFitOut.hpp"
#include "CityWorkplaceTypes.hpp"
#include "mechapunk/sim/Metro.hpp"
#include "mechapunk/sim/Venues.hpp"
#include "mechapunk/sim/Warehouses.hpp"

namespace mechapunk::sim {
namespace construction {
namespace {

using city_build::kWorkplaceTypes;
using city_build::WorkplaceType;

// The buildings of a style, those going up included.
std::int64_t Standing(const City& city, BuildingStyle style) {
    return std::ranges::count(city.buildings, style, &Building::style);
}

// The type of a special workplace; nothing for any other style.
const WorkplaceType* TypeOf(BuildingStyle style) noexcept {
    const auto found = std::ranges::find_if(kWorkplaceTypes, [&](const WorkplaceType& type) {
        return type.venue && type.venue->style == style;
    });
    return found == kWorkplaceTypes.end() ? nullptr : &*found;
}

// A workplace of the type, as high as a plain one within the kind's floors.
SpecialSite SiteOf(const WorkplaceType& type, const ConstructionSettings& rules) {
    return {.kind = BuildingKind::Workplace,
            .style = type.venue->style,
            .floors = std::clamp(static_cast<std::uint32_t>(rules.workplaceFloors) + 1,
                                 std::max(2U, type.venue->minFloors), type.venue->maxFloors),
            .prefix = type.name};
}

}  // namespace

bool IsSpecial(BuildingStyle style) noexcept {
    return HallKindOf(style).has_value() || TypeOf(style) != nullptr;
}

std::vector<SpecialSite> VenueSitesWanted(const WorldState& state, const RoomIndex& rooms) {
    std::vector<SpecialSite> wanted;
    if (std::ranges::contains(state.projects, ProjectReason::VenuesShort, &Project::reason)) {
        return wanted;
    }
    const auto population = static_cast<std::int64_t>(state.robots.size());
    if (Standing(state.city, BuildingStyle::Mall) < population / state.settings.city.residentsPerMall) {
        wanted.push_back(SiteOf(*TypeOf(BuildingStyle::Mall), state.settings.construction));
    }
    for (const BuildingStyle style : {BuildingStyle::Cinema, BuildingStyle::Theater}) {
        const RoomKind kind = *HallKindOf(style);
        const std::int64_t standing = Standing(state.city, style);
        // Busy halls ask more: their average price tells whether they are packed.
        std::int64_t prices = 0;
        std::int64_t halls = 0;
        for (const RoomRef& hall : rooms.RoomsOfKind(kind)) {
            prices += hall.room->pricePercent;
            ++halls;
        }
        const bool packed = halls != 0 && prices / halls >= state.settings.venues.inDemandPercent;
        if (standing >= (population / state.settings.city.residentsPerVenue) + (packed ? 1 : 0)) {
            continue;
        }
        const auto names = VenueNames(kind);
        const auto number = static_cast<std::size_t>(standing);
        // The floors generation draws between, taken in turn.
        const std::size_t floors = style == BuildingStyle::Cinema ? 3 + (number % 2) : 4 + (number % 3);
        wanted.push_back({.kind = BuildingKind::Venue,
                          .style = style,
                          .floors = static_cast<std::uint32_t>(floors),
                          .prefix = names[number % names.size()]});
    }
    return wanted;
}

std::optional<SpecialSite> SpecialWorkplaceWanted(const WorldState& state, Pcg32& random) {
    // A mall's jobs are its shops', and it is raised for its visitors; a metro
    // depot comes with its line, a warehouse when it pays (REQ-330), a hospital
    // when the robots are short of beds (REQ-369).
    const auto apart = [](BuildingStyle style) {
        return style == BuildingStyle::Mall || style == BuildingStyle::Warehouse || style == BuildingStyle::Hospital;
    };
    std::int64_t workplaces = 0;
    std::int64_t beds = 0;
    bool hospitalSite = false;
    for (const Building& building : state.city.buildings) {
        workplaces += building.kind == BuildingKind::Workplace && !apart(building.style) && !IsDepot(building) ? 1 : 0;
        std::int64_t here = 0;
        for (const Room& room : building.rooms) {
            // An empty room of a hospital opens as a ward when it is wanted.
            const bool empty = building.style == BuildingStyle::Hospital && room.kind == RoomKind::VacantStore;
            here += IsWard(room.kind) || empty ? room.capacity : 0;
        }
        beds += here;
        hospitalSite = hospitalSite || (building.style == BuildingStyle::Hospital && here == 0);
    }
    if (!hospitalSite && beds * city_build::kResidentsPerBed < std::ssize(state.robots)) {
        return SiteOf(*TypeOf(BuildingStyle::Hospital), state.settings.construction);
    }
    std::int64_t types = 0;
    std::int64_t special = 0;
    std::int64_t fewest = 0;
    std::vector<const WorkplaceType*> scarcest;
    std::int64_t specialTypes = 0;
    for (const WorkplaceType& type : kWorkplaceTypes) {
        if (type.venue && apart(type.venue->style)) {
            continue;
        }
        ++types;
        if (!type.venue) {
            continue;
        }
        ++specialTypes;
        const std::int64_t standing = Standing(state.city, type.venue->style);
        special += standing;
        if (scarcest.empty() || standing < fewest) {
            scarcest.clear();
            fewest = standing;
        }
        if (standing == fewest) {
            scarcest.push_back(&type);
        }
    }
    if (special * types >= specialTypes * workplaces) {
        return std::nullopt;
    }
    return SiteOf(*scarcest[random.UniformInt(0, static_cast<std::uint32_t>(scarcest.size() - 1))],
                  state.settings.construction);
}

}  // namespace construction

// REQ-256 REQ-320
void World::FinishSpecialSite(Building& building) {
    // The closed office is the building's only room. The first room of the plan
    // takes its id, for the builders remember the job they lost there.
    const Room office = building.rooms.front();
    building.rooms.clear();
    std::vector<RoomKind> opening;
    if (const std::optional<RoomKind> kind = HallKindOf(building.style)) {
        building.rooms = city_build::VenueHallsOf(building, *kind, state_.ids);
        opening.assign(building.rooms.size(), *kind);
    } else if (building.style == BuildingStyle::Mall) {
        for (const city_build::MallStore& store : city_build::MallStoresOf(building)) {
            building.rooms.push_back({.id = state_.ids.Allocate(), .floor = store.floor, .unit = store.unit});
            opening.push_back(store.kind);
        }
    } else {
        city_build::PlaceWorkspaces(building, construction::TypeOf(building.style)->workspace, state_.ids,
                                    static_cast<std::uint32_t>(state_.settings.city.deskAreaSquareMeters));
        if (building.style == BuildingStyle::Warehouse) {
            StaffWarehouse(building, state_.settings.goods);
        }
        if (building.style == BuildingStyle::Hospital) {
            opening = city_build::HospitalRooms(building.rooms.size());
        }
    }
    if (const auto* type = construction::TypeOf(building.style)) {
        building.shift = type->shift;
    }
    if (building.rooms.empty()) {
        building.rooms.push_back(office);  // A corner shop's plan may cut no workspace.
    }
    building.rooms.front().id = office.id;
    for (std::size_t index = 0; index < building.rooms.size(); ++index) {
        Room& room = building.rooms[index];
        room.owner = office.owner;
        if (index < opening.size() && opening[index] != RoomKind::Workspace) {
            room.kind = RoomKind::VacantStore;
            room.name = office.name;
        }
    }
    IndexRooms();
    // A hall or a shop nobody can pay for stays empty; `ReviewUnits` tries again.
    for (std::size_t index = 0; index < opening.size(); ++index) {
        if (opening[index] != RoomKind::Workspace) {
            OpenUnit(building.rooms[index], opening[index]);
        }
    }
}

}  // namespace mechapunk::sim
