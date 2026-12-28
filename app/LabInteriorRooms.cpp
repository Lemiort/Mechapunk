// The furniture of a lab home's interior (LabInterior.hpp): a layer over
// the plan, laid out room by room with the placer of LabFurnish.hpp;
// workplaces' and venues' rooms are furnished in LabInteriorWorkRooms.cpp.

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

#include "LabFurnish.hpp"
#include "mechapunk/sim/architect/CityHallPlan.hpp"

namespace mechapunk {
namespace {

using furnish::Face;
using furnish::Unit;

// Shower in the far corner, toilet against the corridor wall, basin on
// the far side wall.
void Bathroom(Unit& unit) {
    const LabRect& r = unit.Room();
    unit.Place(Ornament::Shower, r.x1 - 0.53F, r.z0 + 0.53F, Face::West);
    unit.Place(Ornament::Toilet, r.x0 + 0.35F, r.z0 + 0.42F, Face::Window);
    unit.Place(Ornament::Washbasin, r.x1 - 0.32F, r.z1 - 0.45F, Face::West);
}

// A kitchen run along the corridor wall and the fridge at its end; the
// table too when the kitchen is deep enough to eat in.
void Kitchen(Unit& unit) {
    const LabRect& r = unit.Room();
    const float run = std::min(3.0F, r.Width() - 0.9F);
    if (run >= 1.0F) {
        unit.Place(Ornament::Kitchen, r.x0 + 0.1F + (run * 0.5F), r.z0 + 0.4F, Face::Window, run);
        unit.Place(Ornament::Fridge, r.x0 + 0.1F + run + 0.4F, r.z0 + 0.45F, Face::Window);
    }
    if (r.Depth() >= 3.0F) {
        const float u = r.x0 + (r.Width() * 0.5F);
        if (unit.Place(Ornament::Table, u, r.z1 - 1.0F, Face::Window)) {
            unit.Place(Ornament::Chair, u - 0.4F, r.z1 - 0.3F, Face::Door);
        }
    }
}

// A sofa facing a screen on the room's side wall at the door end; a table
// if the kitchen had no room for one; a plant in the window corner; in a
// studio the bed against the far end wall.
void Living(Unit& unit, bool studio) {
    const LabRect& r = unit.Room();
    const float v = r.z0 + (r.Depth() * 0.55F);
    if (unit.Place(Ornament::WallScreen, r.x0 + 0.1F, v, Face::East, 0.0F, 1.0F)) {
        unit.Place(Ornament::Sofa, r.x0 + 2.9F, v, Face::West);
    }
    if (studio) {
        unit.Place(Ornament::Bed, r.x1 - 1.15F, r.z1 - 1.0F, Face::West) ||
            unit.Place(Ornament::BedSingle, r.x1 - 1.15F, r.z1 - 0.7F, Face::West);
        unit.Place(Ornament::Wardrobe, r.x1 - 0.4F, r.z0 + 0.7F, Face::West);
    }
    if (!unit.TablePlaced()) {
        const float u = studio ? r.x0 + (r.Width() * 0.55F) : r.x1 - 1.0F;
        if (unit.Place(Ornament::Table, u, r.z0 + 0.9F, Face::Window)) {
            unit.Place(Ornament::Chair, u - 0.4F, r.z0 + 1.6F, Face::Door);
            unit.Place(Ornament::Chair, u + 0.4F, r.z0 + 1.6F, Face::Door);
        }
    }
    unit.Place(Ornament::Plant, r.x0 + 0.4F, r.z1 - 0.4F, Face::Door);
}

// A bed with its head on the far side wall (a narrow room: on the window
// wall), a wardrobe against the hall wall away from the door.
void Bedroom(Unit& unit) {
    const LabRect& r = unit.Room();
    const float middle = (r.z0 + r.z1) * 0.5F;
    // Head against the far side wall, else against the window wall, a double
    // bed before a single one.
    for (const Ornament bed : {Ornament::Bed, Ornament::BedSingle}) {
        const ModelSize size = ModelSizeOf(bed);
        const float along = r.x1 - 0.1F - (size.depth * 0.5F);
        const float window = r.z1 - 0.1F - (size.depth * 0.5F);
        if (unit.Place(bed, along, middle + 0.3F, Face::West) || unit.Place(bed, along, middle, Face::West) ||
            unit.Place(bed, (r.x0 + r.x1) * 0.5F + 0.2F, window, Face::Door) ||
            unit.Place(bed, r.x1 - 0.1F - (size.width * 0.5F), window, Face::Door)) {
            break;
        }
    }
    // A wardrobe against the hall wall, else against a side wall.
    unit.Place(Ornament::Wardrobe, r.x1 - 0.6F, r.z0 + 0.38F, Face::Window) ||
        unit.Place(Ornament::Wardrobe, r.x0 + 0.38F, r.z0 + 1.6F, Face::East) ||
        unit.Place(Ornament::Wardrobe, r.x1 - 0.38F, r.z0 + 0.6F, Face::West);
}

// A table and chairs in the middle.
void Dining(Unit& unit) {
    const LabRect& r = unit.Room();
    const float u = (r.x0 + r.x1) * 0.5F;
    const float v = (r.z0 + r.z1) * 0.5F;
    if (unit.Place(Ornament::Table, u, v, Face::Window)) {
        unit.Place(Ornament::Chair, u - 0.4F, v - 0.65F, Face::Window);
        unit.Place(Ornament::Chair, u + 0.4F, v - 0.65F, Face::Window);
        unit.Place(Ornament::Chair, u - 0.4F, v + 0.65F, Face::Door);
        unit.Place(Ornament::Chair, u + 0.4F, v + 0.65F, Face::Door);
    }
}

// Wardrobes along the side walls, clear of the way through.
void Storage(Unit& unit) {
    const LabRect& r = unit.Room();
    for (float v = r.z0 + 0.6F; v + 0.5F < r.z1; v += 1.05F) {
        unit.Place(Ornament::Wardrobe, r.x1 - 0.32F, v, Face::West);
    }
}

void Study(Unit& unit) {
    const LabRect& r = unit.Room();
    const float v = (r.z0 + r.z1) * 0.5F;
    unit.Place(Ornament::Desk, r.x1 - 0.42F, v, Face::West);
    unit.Place(Ornament::Chair, r.x1 - 1.1F, v, Face::East);
    unit.Place(Ornament::Wardrobe, r.x0 + 0.32F, r.z1 - 0.6F, Face::East) ||
        unit.Place(Ornament::Wardrobe, r.x0 + 0.32F, v, Face::East);
}

void DormRoom(Unit& unit) {
    const LabRect& r = unit.Room();
    unit.Place(Ornament::BedSingle, r.x1 - 0.6F, r.z1 - 1.15F, Face::Door);
    unit.Place(Ornament::Desk, r.x0 + 0.8F, r.z1 - 0.42F, Face::Door);
    unit.Place(Ornament::Chair, r.x0 + 0.8F, r.z1 - 1.1F, Face::Window);
    unit.Place(Ornament::Wardrobe, r.x1 - 0.4F, r.z0 + 1.6F, Face::West);
}

// The washroom's basins along its far side wall.
void Washroom(Unit& unit) {
    const LabRect& r = unit.Room();
    if (r.Width() < 1.4F) {
        return;
    }
    for (float v = r.z0 + 1.5F; v + 0.3F < r.z1; v += 0.8F) {
        unit.Place(Ornament::Washbasin, r.x1 - 0.32F, v, Face::West);
    }
}

// A kitchen run and the fridge along a side wall, past the door; tables
// down the room.
void SharedKitchen(Unit& unit) {
    const LabRect& r = unit.Room();
    const float start = r.z0 + 1.3F;
    const float run = std::min(3.6F, r.z1 - 1.0F - start - 0.8F);
    if (run >= 1.0F) {
        unit.Place(Ornament::Kitchen, r.x0 + 0.4F, start + (run * 0.5F), Face::East, run);
        unit.Place(Ornament::Fridge, r.x0 + 0.45F, start + run + 0.4F, Face::East);
    }
    for (float v = r.z0 + 1.6F; v + 0.75F < r.z1; v += 1.9F) {
        const float u = (r.x0 + 0.75F + r.x1) * 0.5F;
        if (unit.Place(Ornament::Table, u, v, Face::East)) {
            unit.Place(Ornament::Chair, u - 0.7F, v - 0.35F, Face::East);
            unit.Place(Ornament::Chair, u - 0.7F, v + 0.35F, Face::East);
            unit.Place(Ornament::Chair, u + 0.7F, v - 0.35F, Face::West);
            unit.Place(Ornament::Chair, u + 0.7F, v + 0.35F, Face::West);
        }
    }
}

void Shop(Unit& unit) {
    const LabRect& r = unit.Room();
    for (float u = r.x0 + 1.05F; u + 0.9F < r.x1; u += 1.9F) {
        unit.Place(Ornament::ShopShelf, u, r.z1 - 0.32F, Face::Door);
    }
    for (float v = r.z0 + 2.6F; v + 1.0F < r.z1 - 0.8F; v += 1.9F) {
        unit.Place(Ornament::ShopShelf, r.x0 + 0.32F, v, Face::East);
    }
    unit.Place(Ornament::ShopCounter, r.x1 - 1.3F, r.z0 + 1.8F, Face::Door);
    unit.Place(Ornament::Plant, r.x0 + 0.45F, r.z0 + 0.45F, Face::Window);
}

void Lobby(Unit& unit) {
    const LabRect& r = unit.Room();
    const float middle = (r.z0 + r.z1) * 0.5F;
    unit.Place(Ornament::Bench, r.x0 + 0.35F, middle, Face::East);
    unit.Place(Ornament::Bench, r.x1 - 0.35F, middle, Face::West);
    unit.Place(Ornament::Plant, r.x0 + 0.45F, r.z0 + 0.5F, Face::Window);
    unit.Place(Ornament::Plant, r.x1 - 0.45F, r.z0 + 0.5F, Face::Window);
}

void Furnish(const KitParams& p, const LabFloorPlan& plan, const LabUnit& lab, std::vector<KitPiece>& pieces) {
    Unit unit(p, lab, plan.floor, pieces);
    if (p.style == LabStyle::CityHall && lab.kind == LabSpace::Foyer && std::abs(lab.rect.z1 - kCityHallEntrance.z0) < 1.0F) {
        // The ways from the core to the grand stair and round it. REQ-304
        unit.Keep(kGrandStair.flight.x0 + 3.0F - lab.rect.x0, kGrandStair.pastX + 1.0F - lab.rect.x0, 0.0F, lab.rect.Depth());
    }
    // Rooms that seat people last, so beds and kitchens come first.
    for (const LabRoom& room : lab.rooms) {
        if (room.kind == LabRoomKind::Living) {
            continue;
        }
        unit.In(room.local);
        switch (room.kind) {
            case LabRoomKind::Whole:
                switch (lab.kind) {
                    case LabSpace::DormRoom: DormRoom(unit); break;
                    case LabSpace::SharedKitchen: SharedKitchen(unit); break;
                    case LabSpace::Shop: Shop(unit); break;
                    case LabSpace::Lobby:
                        if (lab.enclosure == LabEnclosure::Open) {
                            furnish::FurnishWork(unit, lab);
                        } else {
                            Lobby(unit);
                        }
                        break;
                    default:
                        if (IsHome(lab.kind)) {
                            Living(unit, true);  // A home too small for its rooms.
                        } else {
                            furnish::FurnishWork(unit, lab);
                        }
                        break;
                }
                break;
            case LabRoomKind::Bathroom: Bathroom(unit); break;
            case LabRoomKind::Kitchen: Kitchen(unit); break;
            case LabRoomKind::Bedroom: Bedroom(unit); break;
            case LabRoomKind::Dining: Dining(unit); break;
            case LabRoomKind::Storage: Storage(unit); break;
            case LabRoomKind::Study: Study(unit); break;
            case LabRoomKind::Washroom: Washroom(unit); break;
            case LabRoomKind::ToiletCubicle: unit.Place(Ornament::Toilet, unit.Room().x0 + 0.42F, (unit.Room().z0 + unit.Room().z1) * 0.5F, Face::East); break;
            case LabRoomKind::ShowerCubicle: unit.Place(Ornament::Shower, (unit.Room().x0 + unit.Room().x1) * 0.5F, (unit.Room().z0 + unit.Room().z1) * 0.5F, Face::Door); break;
            default: furnish::FurnishOfficeRoom(unit, lab, room); break;
        }
    }
    for (const LabRoom& room : lab.rooms) {
        if (room.kind == LabRoomKind::Living) {
            unit.In(room.local);
            // A studio sleeps in its room unless it has an alcove.
            const bool alcove = std::ranges::any_of(lab.rooms, [](const LabRoom& other) { return other.kind == LabRoomKind::Bedroom; });
            Living(unit, lab.kind == LabSpace::Studio && !alcove);
        }
    }
}

}  // namespace

void FurnishInterior(const KitParams& params, const LabInterior& interior, std::vector<KitPiece>& pieces) {
    for (const LabFloorPlan& plan : interior.floors) {
        for (const LabUnit& unit : plan.units) {
            Furnish(params, plan, unit, pieces);
        }
    }
}

}  // namespace mechapunk
