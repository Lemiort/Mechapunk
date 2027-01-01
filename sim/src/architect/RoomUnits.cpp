#include "mechapunk/sim/architect/RoomUnits.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>

#include "../ConstructionRules.hpp"
#include "mechapunk/sim/Trade.hpp"
#include "mechapunk/sim/architect/KitPlan.hpp"
#include "mechapunk/sim/architect/PlanRooms.hpp"

namespace mechapunk {
namespace {

// A shelf's front and depth, as modelled (assets/forma/shop_shelf.forma).
constexpr float kShelfWidth = 1.8F;
constexpr float kShelfDepth = 0.5F;

// Whether a shelf fits its unit: off the walls, clear of the door, and not
// before the windows of a shop that looks onto the street.
bool Fits(const LabUnit& unit, const LabFrame& frame, const LabRect& room, const ShelfSpot& spot) {
    constexpr float kMargin = 0.07F;
    constexpr float kDoorHalf = 0.6F;
    constexpr float kDoorDepth = 1.1F;
    constexpr float kWindowClear = 0.9F;
    constexpr float kTouch = 0.01F;
    const bool across = spot.front == ShelfSpot::Front::East;
    const float halfU = (across ? kShelfDepth : kShelfWidth) * 0.5F;
    const float halfV = (across ? kShelfWidth : kShelfDepth) * 0.5F;
    const LabRect box{spot.u - halfU, spot.u + halfU, spot.v - halfV, spot.v + halfV};
    if (box.x0 < room.x0 + kMargin || box.x1 > room.x1 - kMargin || box.z0 < room.z0 + kMargin || box.z1 > room.z1 - kMargin) {
        return false;
    }
    const float door = frame.DoorU(unit.doorX);
    if (box.x0 < door + kDoorHalf - kTouch && box.x1 > door - kDoorHalf + kTouch && box.z0 < kDoorDepth - kTouch) {
        return false;
    }
    // The way to its stock room. REQ-356
    if (unit.backDoorX) {
        const float back = frame.DoorU(*unit.backDoorX);
        if (box.x0 < back + kDoorHalf - kTouch && box.x1 > back - kDoorHalf + kTouch && box.z1 > frame.depth - kDoorDepth + kTouch) {
            return false;
        }
    }
    if (unit.enclosure == LabEnclosure::Boxed) {
        return true;
    }
    return unit.doorOnPlusZ != unit.windowsOnPlusZ ? box.z1 <= frame.depth - kWindowClear : box.z0 >= kWindowClear;
}

// What a unit is fitted out as for a room of this kind.
LabSpace TradeOf(sim::RoomKind kind, LabSpace drawn) {
    switch (kind) {
        case sim::RoomKind::Shop:
        case sim::RoomKind::BlackMarket:
        case sim::RoomKind::CourierDepot: return drawn == LabSpace::Shop ? LabSpace::Shop : LabSpace::Boutique;
        case sim::RoomKind::Bar: return drawn == LabSpace::Kiosk ? LabSpace::Kiosk : LabSpace::Bar;
        case sim::RoomKind::Diner: return drawn == LabSpace::Kiosk ? LabSpace::Kiosk : LabSpace::Cafe;
        // REQ-338
        case sim::RoomKind::Arcade: return LabSpace::Arcade;
        case sim::RoomKind::RepairShop: return LabSpace::RepairShop;
        case sim::RoomKind::Clinic: return LabSpace::Clinic;
        case sim::RoomKind::ChargingBay: return LabSpace::ChargingBay;
        default: return drawn;
    }
}

// Gondolas of four shelves a side, back to back, behind the tills.
// REQ-336
std::vector<ShelfSpot> Gondolas(const LabRect& r) {
    constexpr float kTills = 4.2F;
    constexpr float kShelf = 1.85F;
    constexpr float kPitchU = 9.4F;
    constexpr float kPitchV = 3.3F;
    constexpr float kAisle = 1.2F;
    const float width = r.x1 - r.x0 - kAisle;
    const float depth = r.z1 - r.z0 - kTills;
    // As many whole gondolas as fit, and the aisles between them.
    const int across = std::max(0, static_cast<int>(std::floor((width - (4.0F * kShelf)) / kPitchU)) + 1);
    const int back = std::max(0, static_cast<int>(std::floor(depth / kPitchV)));
    const float u0 = ((r.x0 + r.x1) * 0.5F) - (static_cast<float>(across - 1) * kPitchU * 0.5F);
    const float v0 = r.z0 + kTills + ((depth - (static_cast<float>(back - 1) * kPitchV)) * 0.5F);
    std::vector<ShelfSpot> spots;
    for (int iv = 0; iv < back; ++iv) {
        for (int iu = 0; iu < across; ++iu) {
            const float v = v0 + (static_cast<float>(iv) * kPitchV);
            for (const float shelf : {-1.5F, -0.5F, 0.5F, 1.5F}) {
                const float u = u0 + (static_cast<float>(iu) * kPitchU) + (shelf * kShelf);
                spots.push_back({.u = u, .v = v - 0.26F, .front = ShelfSpot::Front::Door});
                spots.push_back({.u = u, .v = v + 0.26F, .front = ShelfSpot::Front::Window});
            }
        }
    }
    return spots;
}

}  // namespace

bool IsSupermarket(const LabUnit& unit) { return unit.kind == LabSpace::Market && unit.enclosure == LabEnclosure::Boxed; }

std::vector<RoomUnit> RoomUnitsOf(const sim::Building& building, const LabFloorPlan& plan) {
    std::vector<RoomUnit> units;
    std::vector<bool> held(plan.units.size(), false);
    const auto fits = [&](const sim::Room& room, std::uint32_t unit) {
        if (unit >= plan.units.size() || held.at(unit)) {
            return false;
        }
        const LabUnit& space = plan.units.at(unit);
        if (room.kind == sim::RoomKind::Apartment) {
            return ClassOf(space.kind) != sim::ApartmentClass::None;
        }
        // A venue building's rooms stand in its halls (task S8c): a screen in
        // a cinema's, an auditorium in a theater's.
        if (room.kind == sim::RoomKind::Cinema || room.kind == sim::RoomKind::Theater) {
            return space.enclosure == LabEnclosure::Open &&
                   space.kind == (room.kind == sim::RoomKind::Cinema ? LabSpace::Cinema
                                                                     : LabSpace::Auditorium);
        }
        // A mall opens a store in every shop unit and every kiosk of its
        // food court (task Z, step Z3; PlaceMallStores, CityBuildings.cpp).
        return IsShop(space.kind) || space.kind == LabSpace::Kiosk || IsSupermarket(space) ||
               (IsWorkspaceZone(space.kind) && space.enclosure == LabEnclosure::Open);
    };
    // The saved units that fit, first come first held.
    for (const sim::Room& room : building.rooms) {
        if (room.floor != plan.floor) {
            continue;
        }
        RoomUnit entry{.room = room.id};
        if (fits(room, room.unit)) {
            entry.unit = room.unit;
            held.at(room.unit) = true;
        }
        units.push_back(entry);
    }
    // The free open zones in plan order, then the free shops and kiosks.
    std::vector<std::uint32_t> free;
    for (const std::size_t zone : WorkspaceZonesOfFloor(plan)) {
        free.push_back(static_cast<std::uint32_t>(zone));
    }
    for (std::size_t unit = 0; unit < plan.units.size(); ++unit) {
        // Halls only when open: the same test `fits` holds a venue's room to.
        const LabUnit& space = plan.units[unit];
        const bool hall = (space.kind == LabSpace::Cinema || space.kind == LabSpace::Auditorium) &&
                          space.enclosure == LabEnclosure::Open;
        if (IsShop(space.kind) || space.kind == LabSpace::Kiosk || hall) {
            free.push_back(static_cast<std::uint32_t>(unit));
        }
    }
    // A metro depot's crew has a building to itself: its hall is their room.
    // REQ-333
    if (std::ranges::any_of(building.rooms, [&](const sim::Room& room) { return room.floor == plan.floor && room.kind == sim::RoomKind::CrewRoom; })) {
        for (std::size_t unit = 0; unit < plan.units.size(); ++unit) {
            if (plan.units[unit].kind == LabSpace::Lobby && plan.units[unit].enclosure == LabEnclosure::Open) {
                free.push_back(static_cast<std::uint32_t>(unit));
            }
        }
    }
    std::size_t next = 0;
    std::size_t index = 0;
    for (const sim::Room& room : building.rooms) {
        if (room.floor != plan.floor) {
            continue;
        }
        RoomUnit& entry = units.at(index++);
        if (entry.unit.has_value() || room.kind == sim::RoomKind::Apartment) {
            continue;
        }
        while (next < free.size() && held.at(free.at(next))) {
            ++next;
        }
        if (next < free.size()) {
            entry.unit = free.at(next);
            held.at(free.at(next)) = true;
        }
    }
    return units;
}

// REQ-335
void SetTrades(const sim::Building& building, LabFloorPlan& plan) {
    for (const RoomUnit& each : RoomUnitsOf(building, plan)) {
        if (!each.unit) {
            continue;
        }
        LabUnit& unit = plan.units.at(*each.unit);
        const sim::Room& room = *std::ranges::find(building.rooms, each.room, &sim::Room::id);
        if (IsShop(unit.kind) || unit.kind == LabSpace::Kiosk) {
            unit.kind = TradeOf(room.kind, unit.kind);
        }
        unit.supplies = sim::IsOffice(room);  // REQ-339
    }
}

// REQ-335
std::vector<ShelfSpot> ShelfSpotsOf(const LabUnit& unit) {
    if (IsSupermarket(unit) && !unit.rooms.empty()) {
        return Gondolas(unit.rooms.front().local);
    }
    std::vector<ShelfSpot> spots;
    if ((unit.kind != LabSpace::Shop && unit.kind != LabSpace::Boutique) || unit.rooms.empty()) {
        return spots;
    }
    const LabFrame frame = FrameOf(unit);
    const LabRect& r = unit.rooms.front().local;
    const auto add = [&](ShelfSpot spot) {
        if (Fits(unit, frame, r, spot)) {
            spots.push_back(spot);
        }
    };
    constexpr float kFromWall = 0.32F;
    constexpr float kPitch = 1.9F;
    for (float u = r.x0 + 1.05F; u + 0.9F < r.x1; u += kPitch) {
        add({.u = u, .v = r.z1 - kFromWall, .front = ShelfSpot::Front::Door});
    }
    if (unit.kind == LabSpace::Shop) {
        for (float v = r.z0 + 2.6F; v + 1.0F < r.z1 - 0.8F; v += kPitch) {
            add({.u = r.x0 + kFromWall, .v = v, .front = ShelfSpot::Front::East});
        }
        return spots;
    }
    // Back to back on the floor, a counter's room off the back wall.
    constexpr float kPitchU = 3.0F;
    constexpr float kPitchV = 2.4F;
    const float width = r.x1 - r.x0 - 1.2F;
    const float depth = r.z1 - r.z0 - 4.2F;
    const int across = std::max(0, static_cast<int>(std::floor(width / kPitchU)));
    const int back = std::max(0, static_cast<int>(std::floor(depth / kPitchV)));
    const float u0 = r.x0 + 0.6F + ((width - (static_cast<float>(across) * kPitchU)) * 0.5F) + (kPitchU * 0.5F);
    const float v0 = r.z0 + 1.6F + ((depth - (static_cast<float>(back) * kPitchV)) * 0.5F) + (kPitchV * 0.5F);
    for (int iv = 0; iv < back; ++iv) {
        for (int iu = 0; iu < across; ++iu) {
            const float u = u0 + (static_cast<float>(iu) * kPitchU);
            const float v = v0 + (static_cast<float>(iv) * kPitchV);
            add({.u = u, .v = v - 0.26F, .front = ShelfSpot::Front::Door});
            add({.u = u, .v = v + 0.26F, .front = ShelfSpot::Front::Window});
        }
    }
    return spots;
}

// REQ-335
std::vector<std::pair<sim::EntityId, std::int64_t>> ShopShelvesOf(const sim::Building& building) {
    std::vector<std::pair<sim::EntityId, std::int64_t>> shelves;
    const auto isShop = [](const sim::Room& room) { return room.kind == sim::RoomKind::Shop; };
    if (std::ranges::none_of(building.rooms, isShop)) {
        return shelves;
    }
    KitParams params;
    if (building.kind == sim::BuildingKind::Habitat) {
        // The ground floor as it was cut, or as the lowest floor was.
        params = HabitatPlanParams(building, building.floorDemand.empty() ? sim::city_build::kHabitatDemand : building.floorDemand.front().demand);
        if (sim::construction::IsDormitorySite(building)) {
            params.style = LabStyle::Dorm;
            params = Clamped(params);
        }
    } else {
        params = WorkplacePlanParams(building);
    }
    LabInterior interior = PlanInterior(params);
    std::vector<std::int64_t> counts(building.rooms.size(), 0);
    for (LabFloorPlan& plan : interior.floors) {
        if (std::ranges::none_of(building.rooms, [&](const sim::Room& room) { return isShop(room) && room.floor == plan.floor; })) {
            continue;
        }
        SetTrades(building, plan);
        for (const RoomUnit& each : RoomUnitsOf(building, plan)) {
            if (each.unit) {
                const auto at = std::ranges::find(building.rooms, each.room, &sim::Room::id) - building.rooms.begin();
                counts.at(static_cast<std::size_t>(at)) = std::ssize(ShelfSpotsOf(plan.units.at(*each.unit)));
            }
        }
    }
    for (std::size_t at = 0; at < counts.size(); ++at) {
        if (isShop(building.rooms[at])) {
            shelves.emplace_back(building.rooms[at].id, counts[at]);
        }
    }
    return shelves;
}

}  // namespace mechapunk
