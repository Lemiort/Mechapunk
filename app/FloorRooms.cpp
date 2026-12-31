// REQ-139
// A floor's rooms read off the re-plan (task S6, steps S6c and S6f): each
// sim room stands in the unit `RoomUnitsOf` gives it, its tile the unit's
// rectangle, and its spots come from the pieces `FurnishInterior` laid in
// the unit - reached through the unit's rectangle, for `KitPiece::index` is
// a mesh-variant hash, not the unit's: lying on the beds, sitting on the
// seats, standing at the working furniture, the room's remaining occupants on
// the unit's free floor 0.6 m apart, and the venue's staff behind its
// counters. A spot stands at its piece's box, turned to the piece's
// `facing`, at the height its pose sits or lies at; its `approach` runs
// from the unit's door to the piece. Every spot stands on the floor the
// cutaway draws: the kit's massing of the building.

#include "FloorRooms.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include <glm/geometric.hpp>
#include <glm/trigonometric.hpp>

#include "BuildingKit.hpp"
#include "PlanWays.hpp"
#include "mechapunk/sim/architect/BuildingPlan.hpp"
#include "mechapunk/sim/architect/KitPlan.hpp"

namespace mechapunk {
namespace {

// The pose and the height above the floor a spot takes on a piece, and
// whether the room's staff stand behind it. The heights are the bed and seat
// tops the poses are drawn at, as the plate layouts calibrated them
// (the bed at 0.67, the stool at 0.31);
// `ModelSizeOf`'s lift is 0 for every piece below, so the piece's own y adds
// nothing to them.
struct SpotForm {
    Pose pose{Pose::Standing};
    float lift{0.0F};
    bool counter{false};
    bool before{false};  // Standing on the floor before its front, facing it.
};

// REQ-136
std::optional<SpotForm> FormOf(Ornament ornament) {
    switch (ornament) {
        // Lying on the bed: the mattress top under the robot.
        case Ornament::Bed:
        case Ornament::BedSingle:
            return SpotForm{.pose = Pose::Lying, .lift = 0.67F};
        case Ornament::HospitalBed:
            return SpotForm{.pose = Pose::Lying, .lift = 0.88F};
        // Sitting on the seat: the seat top at the robot's hip. A cafe table
        // takes no spot of its own - a chair is always furnished beside it
        // (LabInteriorShops.cpp), and the chair is the place.
        case Ornament::Sofa:
        case Ornament::Chair:
        case Ornament::SeatRow:
        case Ornament::Bench:
            return SpotForm{.pose = Pose::Sitting};
        case Ornament::Stool:
            return SpotForm{.pose = Pose::Sitting, .lift = 0.335F};
        // Standing at the piece: no working pose exists (Props.hpp:102).
        case Ornament::Desk:
            return SpotForm{};
        case Ornament::Workbench:
        case Ornament::Machine:
            return SpotForm{.before = true};
        // The staff stand behind the counter, facing its front.
        case Ornament::ShopCounter:
        case Ornament::BarCounter:
        case Ornament::FoodCounter:
            return SpotForm{.counter = true};
        default:
            return std::nullopt;
    }
}

// The piece's front by its quarter turn: 0 +z, 1 +x, 2 -z, 3 -x.
glm::vec3 FrontOf(std::uint8_t facing) {
    switch (facing % 4U) {
        case 1U: return {1.0F, 0.0F, 0.0F};
        case 2U: return {0.0F, 0.0F, -1.0F};
        case 3U: return {-1.0F, 0.0F, 0.0F};
        default: return {0.0F, 0.0F, 1.0F};
    }
}

float YawFacing(std::uint8_t facing) {
    return static_cast<float>(facing % 4U) * 90.0F;
}

glm::vec3 CentreOf(const KitPiece& piece) {
    return {(piece.minimum.x + piece.maximum.x) * 0.5F, 0.0F,
            (piece.minimum.z + piece.maximum.z) * 0.5F};
}

bool Inside(const KitPiece& box, float x, float z) {
    return x > box.minimum.x && x < box.maximum.x && z > box.minimum.z &&
           z < box.maximum.z;
}

// A point on the floor by the piece, on the side its door stands on: the
// robot's way in, past the piece's box.
glm::vec3 ByPiece(const KitPiece& piece, const glm::vec3& door) {
    const glm::vec3 centre = CentreOf(piece);
    glm::vec3 to = door - centre;
    to.y = 0.0F;
    const float length = glm::length(to);
    if (length > 0.001F) {
        to /= length;
    } else {
        to = {0.0F, 0.0F, 1.0F};
    }
    const float reach =
        std::max(piece.maximum.x - piece.minimum.x,
                 piece.maximum.z - piece.minimum.z) *
            0.5F +
        0.25F;
    return centre + (to * reach);
}

template <typename Span>
bool AnyInside(const Span& span, float x, float z) {
    return std::ranges::any_of(span, [&](const KitPiece* piece) {
        return Inside(*piece, x, z);
    });
}

// Whether a floor point stands on the drawn floor: within one of the
// massing's rectangles of the floor, with the slack the spot check allows.
// The interior is read in its own style (a skyscraper's as a point tower's),
// so a unit can reach past the massing the cutaway draws, where no floor is;
// a spot there is left out. No rectangles: no massing known, every point on.
bool OnFloor(std::span<const LabRect> rects, float x, float z) {
    constexpr float kSlack = 0.35F;
    if (rects.empty()) {
        return true;
    }
    return std::ranges::any_of(rects, [&](const LabRect& rect) {
        return x >= rect.x0 - kSlack && x <= rect.x1 + kSlack &&
               z >= rect.z0 - kSlack && z <= rect.z1 + kSlack;
    });
}

// How far inside the unit's door wall the way in stands (meters): the door's
// band is kept clear of furniture by the placer (LabFurnish.hpp).
constexpr float kDoorInside = 0.6F;

// The unit's free floor holds the room's remaining occupants, standing 0.6 m
// apart and facing the door: grid points inside the unit's rectangle and on
// the drawn floor (`OnFloor`), clear of every wall and of every piece of the
// floor.
void FillFree(std::vector<Spot>& spots, const LabRect& rect,
              std::span<const LabRect> plate,
              std::span<const KitPiece* const> walls,
              std::span<const KitPiece* const> pieces, const glm::vec3& door,
              std::size_t wanted) {
    constexpr float kPitch = 0.6F;
    constexpr float kInset = 0.35F;
    if (rect.Width() < 2.0F * kInset || rect.Depth() < 2.0F * kInset) {
        return;
    }
    for (float z = rect.z0 + kInset;
         z <= rect.z1 - kInset && spots.size() < wanted; z += kPitch) {
        for (float x = rect.x0 + kInset;
             x <= rect.x1 - kInset && spots.size() < wanted; x += kPitch) {
            if (AnyInside(walls, x, z) || AnyInside(pieces, x, z) ||
                !OnFloor(plate, x, z)) {
                continue;
            }
            spots.push_back({.position = {x, 0.0F, z},
                             .yawDegrees =
                                 glm::degrees(std::atan2(door.x - x, door.z - z)),
                             .pose = Pose::Standing,
                             .approach = {door}});
        }
    }
}

// The spots of one room on its unit's furniture, in the order the room's
// occupants take them: a resident's bed and seat paired - `homeWalk` and
// `SpotFor` read the bed at 2i and the seat at 2i+1 - then the remaining
// seats, the working furniture, the free floor, and the counters last so
// they stay the `staffSpots` range.
void PatchRoom(RoomPlan& room, const sim::Room& source, const LabUnit& unit,
               std::span<const KitPiece* const> walls,
               std::span<const KitPiece* const> furniture,
               std::span<const LabRect> plate, const LabRect& rect) {
    const LabFrame frame = FrameOf(unit);
    // The way in: 0.6 m inside the unit's door, on its door wall. A turned
    // unit's door stands in its +-x wall and its `doorX` runs along z, so
    // the frame's axes swap there (LabPlan.hpp's `FrameOf`, the walls'
    // `Turned`, LabInteriorWalls.cpp).
    const float along = frame.X(frame.DoorU(unit.doorX));
    const float inside = frame.Z(kDoorInside);
    const glm::vec3 door = unit.turned ? glm::vec3{inside, 0.0F, along}
                                       : glm::vec3{along, 0.0F, inside};

    std::vector<Spot> beds;
    std::vector<Spot> seats;
    std::vector<Spot> working;
    std::vector<Spot> counters;
    for (const KitPiece* pointer : furniture) {
        const KitPiece& piece = *pointer;
        const auto form = FormOf(piece.ornament);
        if (!form) {
            continue;
        }
        const glm::vec3 centre = CentreOf(piece);
        if (centre.x <= rect.x0 || centre.x >= rect.x1 || centre.z <= rect.z0 ||
            centre.z >= rect.z1) {
            continue;
        }
        Spot spot;
        if (form->counter || form->before) {
            // Behind the counter: past its box on the side its front does
            // not face, facing the room the way the counter does. Before a
            // machine: past its front, facing it.
            const glm::vec3 front = FrontOf(piece.facing);
            const float half = std::abs(front.x) > 0.5F
                                   ? (piece.maximum.x - piece.minimum.x) * 0.5F
                                   : (piece.maximum.z - piece.minimum.z) * 0.5F;
            spot.position = centre + front * (form->before ? half + 0.3F : -(half + 0.3F));
        } else {
            spot.position = {centre.x, form->lift, centre.z};
        }
        // A spot a piece gives can stand past the drawn floor (`OnFloor`):
        // such a spot is left out, the order of the rest kept.
        if (!OnFloor(plate, spot.position.x, spot.position.z)) {
            continue;
        }
        // No place at a machine whose front is taken: the free floor has more.
        if (form->before && (AnyInside(walls, spot.position.x, spot.position.z) ||
                             AnyInside(furniture, spot.position.x, spot.position.z) || spot.position.x <= rect.x0 ||
                             spot.position.x >= rect.x1 || spot.position.z <= rect.z0 || spot.position.z >= rect.z1)) {
            continue;
        }
        spot.yawDegrees = YawFacing(form->before ? static_cast<std::uint8_t>(piece.facing + 2U) : piece.facing);
        spot.pose = form->pose;
        spot.approach = {door, ByPiece(piece, door)};
        if (form->counter) {
            counters.push_back(spot);
        } else if (form->pose == Pose::Lying) {
            beds.push_back(spot);
        } else if (form->pose == Pose::Sitting) {
            seats.push_back(spot);
        } else {
            working.push_back(spot);
        }
    }

    std::vector<Spot> spots;
    std::size_t pairs = std::max(beds.size(), seats.size());
    if (room.home) {
        // Every sleeper has a bed at 2i and a seat at 2i+1 of its own; short of
        // seats it stands on the free floor, never at another's bed.
        // REQ-332
        const std::size_t sleepers = std::max<std::size_t>(beds.size(), source.capacity);
        std::vector<Spot> standing;
        FillFree(standing, rect, plate, walls, furniture, door, sleepers);
        seats.insert(seats.begin() + static_cast<std::ptrdiff_t>(std::min(seats.size(), sleepers)), standing.begin(),
                     standing.begin() + static_cast<std::ptrdiff_t>(std::min(standing.size(), sleepers - std::min(seats.size(), sleepers))));
        for (std::size_t index = beds.size(); index < std::min(sleepers, seats.size()); ++index) {
            beds.push_back(seats[index]);  // No bed was placed: it stays where it sits.
        }
        pairs = std::max(beds.size(), seats.size());
    }
    for (std::size_t index = 0; index < pairs; ++index) {
        if (index < beds.size()) {
            spots.push_back(beds[index]);
        }
        if (index < seats.size()) {
            spots.push_back(seats[index]);
        }
    }
    spots.insert(spots.end(), working.begin(), working.end());
    FillFree(spots, rect, plate, walls, furniture, door, source.capacity);
    spots.insert(spots.end(), counters.begin(), counters.end());
    room.spots = std::move(spots);
    room.staffSpots = counters.size();
}

// The tile of a room no unit is left for: its floor's core, else the floor's
// inside, in lot-centred metres; nothing where the floor holds no plan.
LabRect UnitlessRectOf(const InteriorRead& read, const LabFloorPlan& plan) {
    LabRect rect = plan.core.Width() >= 1.0F ? plan.core : plan.inside;
    const float halfWidth = static_cast<float>(read.params.lotWidth) * 0.5F;
    const float halfDepth = static_cast<float>(read.params.lotDepth) * 0.5F;
    rect.x0 -= halfWidth;
    rect.x1 -= halfWidth;
    rect.z0 -= halfDepth;
    rect.z1 -= halfDepth;
    return rect;
}

}  // namespace

std::vector<LabRect> DrawnFloorOf(const sim::Building& building, std::uint32_t floor) {
    const KitParams params = PlanParamsOf(building);
    const float halfWidth = static_cast<float>(params.lotWidth) * 0.5F;
    const float halfDepth = static_cast<float>(params.lotDepth) * 0.5F;
    std::vector<LabRect> rects;
    for (const Mass& mass : MassingOf(params)) {
        if (mass.firstFloor <= floor && floor < mass.endFloor) {
            rects.push_back({static_cast<float>(mass.x0) - halfWidth,
                             static_cast<float>(mass.x1) - halfWidth,
                             static_cast<float>(mass.z0) - halfDepth,
                             static_cast<float>(mass.z1) - halfDepth});
        }
    }
    return rects;
}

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
        return IsShop(space.kind) || space.kind == LabSpace::Kiosk ||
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

std::vector<RoomPlan> RoomsOfFloor(const sim::Building& building, const InteriorReplan& replan,
                                   std::uint32_t floor) {
    std::vector<RoomPlan> rooms;
    const LabFloorPlan* floorPlan = FloorPlanOf(replan, floor);
    const InteriorRead* read =
        floorPlan != nullptr ? &replan.reads.at(replan.floorRead.at(floor)) : nullptr;
    const std::vector<RoomUnit> units =
        floorPlan != nullptr ? RoomUnitsOf(building, *floorPlan) : std::vector<RoomUnit>{};
    // The floor's walls and furniture in lot metres, as the pieces carry
    // them: the walls keep the free-floor spots off them, the furniture
    // gives the spots. Furniture is never cut, so the read's pieces are the
    // furnished unit's. A read without pieces - a building not open - gives
    // its rooms no spots: their ways start at the door.
    std::vector<const KitPiece*> walls;
    std::vector<const KitPiece*> furniture;
    if (read != nullptr) {
        for (const KitPiece& piece : read->pieces) {
            if (piece.floor != floor) {
                continue;
            }
            if (piece.kind == PieceKind::Furniture) {
                furniture.push_back(&piece);
            } else if (piece.kind == PieceKind::Wall || piece.kind == PieceKind::Partition) {
                walls.push_back(&piece);
            }
        }
    }
    const bool spotted = read != nullptr && !read->pieces.empty();
    const std::vector<LabRect> drawn = spotted ? DrawnFloorOf(building, floor) : std::vector<LabRect>{};
    std::size_t index = 0;
    for (const sim::Room& room : building.rooms) {
        if (room.floor != floor) {
            continue;
        }
        RoomPlan plan{.room = room.id, .home = room.kind == sim::RoomKind::Apartment};
        plan.unit = floorPlan != nullptr ? units.at(index).unit : std::nullopt;
        ++index;
        LabRect rect;
        if (plan.unit.has_value()) {
            rect = UnitRectOf(replan, floor, *plan.unit);
        } else if (floorPlan != nullptr) {
            rect = UnitlessRectOf(*read, *floorPlan);
        } else if (!HasKit(building.style)) {
            // The station's hall is all of its lot (REQ-308).
            const float half = static_cast<float>(building.lotWidth) * 0.5F;
            const float deep = static_cast<float>(building.lotDepth) * 0.5F;
            rect = {.x0 = -half, .x1 = half, .z0 = -deep, .z1 = deep};
        }
        plan.minimum = {rect.x0, 0.0F, rect.z0};
        plan.maximum = {rect.x1, kWallHeightMeters, rect.z1};
        // The square has its own (SquareSpots.hpp).
        if (spotted && room.kind != sim::RoomKind::Square && rect.x0 < rect.x1 && rect.z0 < rect.z1) {
            if (plan.unit.has_value()) {
                PatchRoom(plan, room, floorPlan->units.at(*plan.unit), walls, furniture, drawn, rect);
            } else {
                const glm::vec3 middle{(rect.x0 + rect.x1) * 0.5F, 0.0F, (rect.z0 + rect.z1) * 0.5F};
                FillFree(plan.spots, rect, drawn, walls, furniture, middle, room.capacity);
            }
        }
        rooms.push_back(std::move(plan));
    }
    return rooms;
}

std::vector<NavPoint> WayOutOf(const InteriorReplan& replan, std::uint32_t floor,
                               const RoomPlan& room, std::size_t spot) {
    const LabFloorPlan* labFloor = FloorPlanOf(replan, floor);
    if (labFloor == nullptr) {
        return {};
    }
    const InteriorRead& read = replan.reads.at(replan.floorRead.at(floor));
    const bool fromSpot = spot < room.spots.size();
    if (room.unit.has_value() && *room.unit < labFloor->units.size()) {
        return WayOut(read.params, read.interior, floor, labFloor->units.at(*room.unit),
                      fromSpot ? std::optional<glm::vec3>{room.spots.at(spot).position}
                               : std::nullopt);
    }
    // No unit left for the room: it stands in its floor's core, and a spot
    // steps to the core's hall before the way down.
    std::vector<NavPoint> way;
    if (fromSpot) {
        way.push_back({.position = room.spots.at(spot).position, .floor = floor});
    }
    const std::vector<NavPoint> fromCore = WayFromCore(read.params, read.interior, floor);
    way.insert(way.end(), fromCore.begin(), fromCore.end());
    return way;
}

}  // namespace mechapunk
