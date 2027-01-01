// REQ-304
// City Hall's own rooms, on floors laid out by LabInteriorWork.cpp: counters
// beside the entrance hall, offices up both towers, the mayor's office over the
// emblem, and at the top the council chamber and the ceremony hall.

#include "LabInteriorCivic.hpp"

#include <algorithm>
#include <cstddef>

#include "mechapunk/sim/architect/CityHallPlan.hpp"

namespace mechapunk::civic {
namespace {

constexpr float kWall = 0.2F;
constexpr int kEntranceBack = static_cast<int>(kCityHallEntrance.z0);

// The middle of a wall from `from` to `to` with a double door in it: the wall
// on each side of the door and what is over it.
void Doored(LabUnit& unit, bool alongX, float line, float length, float door, float half, float height) {
    const auto add = [&](float a, float b, bool lintel) {
        if (b - a > 0.05F) {
            unit.walls.push_back({alongX ? LabRect{a, b, line, line + kWall} : LabRect{line, line + kWall, a, b}, lintel, height});
        }
    };
    add(0.0F, door - half, false);
    add(door - half, door + half, true);
    add(door + half, length, false);
}

// The storeroom behind the customs counters: a wall to them, with a door, and
// one to the foyer.
// REQ-356
void WallCustomsStore(LabFloorPlan& plan) {
    const auto store = std::ranges::find_if(plan.units, [&](const LabUnit& unit) { return plan.floor == 0 && unit.kind == LabSpace::Stock; });
    if (store == plan.units.end()) {
        return;
    }
    const auto counters = std::ranges::find_if(plan.units, [&](const LabUnit& unit) {
        return unit.kind == LabSpace::Counters && unit.rect.x0 < store->rect.x1 && unit.rect.x1 > store->rect.x0;
    });
    if (counters == plan.units.end()) {
        return;
    }
    store->storeOf = static_cast<std::uint32_t>(counters - plan.units.begin());
    const float width = store->rect.Width();
    const float depth = store->rect.Depth();
    Doored(*store, true, depth - kWall, width, width * 0.5F, 0.6F, 0.0F);
    store->walls.push_back({{width - kWall, width, 0.0F, depth - kWall}, false, 0.0F});
}

}  // namespace

void KeepCoreBehindTheStair(const KitParams& p, std::vector<char>& shared) {
    const auto from = static_cast<std::ptrdiff_t>(kEntranceBack) * p.lotWidth;
    std::fill(shared.begin() + from, shared.end(), char{0});
}

std::vector<kit::Rect> Regions(const KitParams& p, const kit::Rect& core) {
    const int west = p.lotWidth / 3;
    const int east = p.lotWidth - west;
    const int half = p.lotDepth / 2;
    return {{0, west, half, p.lotDepth},          {east, p.lotWidth, half, p.lotDepth},
            {0, west, 0, half},                   {east, p.lotWidth, 0, half},
            {west, east, 0, core.z0},             {west, east, core.z0, core.z1},
            {west, east, core.z1, kEntranceBack}, {west, east, kEntranceBack, p.lotDepth}};
}

LabSpace SpaceOf(const KitParams& p, std::uint32_t floor, const kit::Rect& zone) {
    const int west = p.lotWidth / 3;
    const bool wing = zone.x1 <= west || zone.x0 >= p.lotWidth - west;
    if (wing) {
        if (floor > 0) {
            return LabSpace::Office;
        }
        if (zone.z0 >= p.lotDepth / 2) {
            return LabSpace::Counters;
        }
        // Customs, at the west counters, keeps its goods behind them (REQ-356);
        // behind the city's own there is room to wait.
        return zone.x1 <= west ? LabSpace::Stock : LabSpace::Foyer;
    }
    const bool front = zone.z0 >= kEntranceBack;
    const bool back = zone.z1 < kEntranceBack && zone.z0 < p.lotDepth / 4 && zone.x1 - zone.x0 > 10;
    if (floor == kCityHallMayorFloor && front) {
        return LabSpace::MayorOffice;
    }
    const bool open = floor < kCityHallEntranceFloors && (front || floor == 0);
    if (open || floor >= kCityHallHallFloor || (!front && !back)) {
        return LabSpace::Foyer;
    }
    // No window looks in between the towers on the floors below the mayor's.
    return floor < kCityHallBlockFloors ? LabSpace::Stock : LabSpace::Office;
}

LabSpace HallOf(const KitParams& p, const Mass& mass) {
    if (mass.firstFloor == 0) {
        return LabSpace::PublicHall;
    }
    if (mass.firstFloor != kCityHallHallFloor) {
        return LabSpace::Plant;
    }
    return mass.x0 < p.lotWidth / 2 ? LabSpace::CouncilChamber : LabSpace::CeremonyHall;
}

void WallRooms(const KitParams& p, LabInterior& interior) {
    for (LabFloorPlan& plan : interior.floors) {
        WallCustomsStore(plan);
        // The doors stand before the core, where the foyer is.
        const float door = (plan.core.z1 + kCityHallEntrance.z0) * 0.5F;
        for (LabUnit& unit : plan.units) {
            const float width = unit.rect.Width();
            const float depth = unit.rect.Depth();
            if (unit.kind == LabSpace::CouncilChamber) {
                Doored(unit, false, width - kWall, depth, door - unit.rect.z0, 1.5F, unit.height);
            } else if (unit.kind == LabSpace::CeremonyHall) {
                Doored(unit, false, 0.0F, depth, door - unit.rect.z0, 1.5F, unit.height);
            } else if (unit.kind == LabSpace::MayorOffice) {
                const float high = p.floorHeight - p.slabThickness;
                Doored(unit, true, 0.0F, width, width * 0.5F, 0.9F, high);
                unit.walls.push_back({{0.0F, kWall, kWall, depth}, false, high});
                unit.walls.push_back({{width - kWall, width, kWall, depth}, false, high});
            }
        }
    }
}

}  // namespace mechapunk::civic
