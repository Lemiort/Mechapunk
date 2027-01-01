#pragma once

// The furniture layer's placer (LabInteriorRooms.cpp, LabInteriorWorkRooms.cpp):
// a unit's furniture laid out in its own frame (u along the unit from the
// end nearer its door, v from the door's wall to the far wall; an open
// zone's frame is the lot's). A piece goes only where it fits inside its
// room, clear of every door, way and of what is already there, so a small
// room simply holds less; nothing tall stands against a window.

#include <algorithm>
#include <cstdint>
#include <vector>

#include "BuildingKit.hpp"
#include "mechapunk/sim/architect/LabPlan.hpp"
#include "mechapunk/sim/architect/RoomUnits.hpp"

namespace mechapunk::furnish {

enum class Face : std::uint8_t { Window, Door, East, West };  // Where a piece's front looks (local).

struct Box {
    float u0, u1, v0, v1;
    [[nodiscard]] bool Overlaps(const Box& other) const {
        return u0 < other.u1 - 0.01F && other.u0 < u1 - 0.01F && v0 < other.v1 - 0.01F && other.v0 < v1 - 0.01F;
    }
};

class Unit {
public:
    Unit(const KitParams& p, const LabUnit& unit, std::uint32_t floor, std::vector<KitPiece>& pieces)
        : unit_(unit), frame_(FrameOf(unit)), floor_(floor), pieces_(pieces) {
        y0_ = (static_cast<float>(floor) * p.floorHeight) + p.slabThickness;
        // Homes look out opposite their door; a shop onto the street it opens on.
        windowV_ = unit.doorOnPlusZ != unit.windowsOnPlusZ ? frame_.depth : 0.0F;
        for (const LabWall& wall : unit.walls) {
            taken_.push_back({wall.local.x0, wall.local.x1, wall.local.z0, wall.local.z1});
        }
        if (unit.enclosure == LabEnclosure::Open) {
            // An open zone: a way along every side that is not an outside
            // wall (the zone's frame is the lot's, unturned).
            const float w = frame_.width;
            const float d = frame_.depth;
            constexpr float kWay = 0.8F;
            if ((unit.facade & 1U) == 0) taken_.push_back({0.0F, kWay, 0.0F, d});
            if ((unit.facade & 2U) == 0) taken_.push_back({w - kWay, w, 0.0F, d});
            if ((unit.facade & 4U) == 0) taken_.push_back({0.0F, w, 0.0F, kWay});
            if ((unit.facade & 8U) == 0) taken_.push_back({0.0F, w, d - kWay, d});
            return;
        }
        // Keep every way in clear: the unit's door and each door inside.
        const float door = frame_.DoorU(unit.doorX);
        taken_.push_back({door - 0.6F, door + 0.6F, 0.0F, 1.1F});
        if (unit.backDoorX) {
            const float back = frame_.DoorU(*unit.backDoorX);
            taken_.push_back({back - 0.6F, back + 0.6F, frame_.depth - 1.1F, frame_.depth});
        }
        for (const LabWall& wall : unit.walls) {
            if (!wall.lintel) {
                continue;
            }
            const LabRect& r = wall.local;
            taken_.push_back(r.Width() > r.Depth() ? Box{r.x0, r.x1, r.z0 - 0.9F, r.z1 + 0.9F}
                                                   : Box{r.x0 - 0.9F, r.x1 + 0.9F, r.z0, r.z1});
        }
    }

    void In(const LabRect& room) { room_ = room; }
    [[nodiscard]] const LabRect& Room() const { return room_; }
    [[nodiscard]] bool TablePlaced() const { return table_; }
    [[nodiscard]] bool BedPlaced() const { return bed_; }

    // A piece centred at (u, v) of the unit, its front toward `face`;
    // `stretch` widens it along its front (kitchens). False when it does not
    // fit in the room.
    bool Place(Ornament ornament, float u, float v, Face face, float stretch = 0.0F, float lift = 0.0F) {
        const ModelSize size = ModelSizeOf(ornament);
        const float wide = stretch > 0.0F ? stretch : size.width;
        const bool across = face == Face::East || face == Face::West;
        const float halfU = (across ? size.depth : wide) * 0.5F;
        const float halfV = (across ? wide : size.depth) * 0.5F;
        const Box box{u - halfU, u + halfU, v - halfV, v + halfV};
        constexpr float kMargin = 0.07F;
        if (box.u0 < room_.x0 + kMargin || box.u1 > room_.x1 - kMargin || box.v0 < room_.z0 + kMargin ||
            box.v1 > room_.z1 - kMargin || std::ranges::any_of(taken_, [&](const Box& other) { return box.Overlaps(other); })) {
            return false;
        }
        // Nobody stands a wardrobe, a fridge, shelves or a kitchen run against
        // the windows.
        constexpr float kWindowClear = 0.9F;
        const bool tall = ornament == Ornament::Wardrobe || ornament == Ornament::Fridge ||
                          ornament == Ornament::ShopShelf || ornament == Ornament::Kitchen || ornament == Ornament::Rack;
        if (tall && NearWindow(box, kWindowClear)) {
            return false;
        }
        taken_.push_back(box);
        table_ = table_ || ornament == Ornament::Table;
        bed_ = bed_ || ornament == Ornament::Bed || ornament == Ornament::BedSingle;
        const LabRect world = frame_.World({box.u0, box.u1, box.v0, box.v1});
        const float y = y0_ + size.lift + lift;
        KitPiece piece{.minimum = {world.x0, y, world.z0},
                       .maximum = {world.x1, y + size.height, world.z1},
                       .kind = PieceKind::Furniture,
                       .floor = floor_};
        piece.ornament = ornament;
        piece.facing = Facing(face);
        piece.index = static_cast<std::uint32_t>((pieces_.size() * 2654435761ULL) >> 7U) % 97U;
        pieces_.push_back(piece);
        return true;
    }

    // The shelves of a shop, where the simulation counts them too.
    // REQ-335
    void PlaceShelves() {
        for (const ShelfSpot& spot : ShelfSpotsOf(unit_)) {
            Place(Ornament::ShopShelf, spot.u, spot.v,
                  spot.front == ShelfSpot::Front::Door ? Face::Door : spot.front == ShelfSpot::Front::Window ? Face::Window : Face::East);
        }
    }

    // A plain box (a stage, a riser, a screen) at (u0..u1, v0..v1) from
    // `y0` to `y1` above the floor: part of the room, so furniture may
    // stand on it.
    void Block(float u0, float u1, float v0, float v1, float y0, float y1, PieceKind kind) {
        const LabRect world = frame_.World({u0, u1, v0, v1});
        pieces_.push_back({.minimum = {world.x0, y0_ + y0, world.z0}, .maximum = {world.x1, y0_ + y1, world.z1}, .kind = kind, .floor = floor_});
    }
    // A box in a paint of its own, whole when its floor is opened.
    void Painted(float u0, float u1, float v0, float v1, float y0, float y1, Paint paint) {
        Block(u0, u1, v0, v1, y0, y1, PieceKind::Furniture);
        pieces_.back().paint = paint;
    }
    // The piece just laid.
    [[nodiscard]] KitPiece& Last() { return pieces_.back(); }
    // Keeps (u0..u1, v0..v1) clear of furniture.
    void Keep(float u0, float u1, float v0, float v1) { taken_.push_back({u0, u1, v0, v1}); }
    [[nodiscard]] const LabUnit& Lab() const { return unit_; }

private:
    [[nodiscard]] bool NearWindow(const Box& box, float clear) const {
        switch (unit_.enclosure) {
            case LabEnclosure::Boxed: return false;
            case LabEnclosure::Open:
                return ((unit_.facade & 1U) != 0 && box.u0 < clear) || ((unit_.facade & 2U) != 0 && box.u1 > frame_.width - clear) ||
                       ((unit_.facade & 4U) != 0 && box.v0 < clear) || ((unit_.facade & 8U) != 0 && box.v1 > frame_.depth - clear);
            case LabEnclosure::Home: break;
        }
        return windowV_ > 0.0F ? box.v1 > windowV_ - clear : box.v0 < clear;
    }

    // Quarter turns of the model's front (+z) to where it looks.
    [[nodiscard]] std::uint8_t Facing(Face face) const {
        if (frame_.turned) {  // v along x, u along z.
            switch (face) {
                case Face::Window: return frame_.sv > 0.0F ? 1 : 3;
                case Face::Door: return frame_.sv > 0.0F ? 3 : 1;
                case Face::East: return frame_.mirror ? 2 : 0;
                case Face::West: return frame_.mirror ? 0 : 2;
            }
        }
        switch (face) {
            case Face::Window: return frame_.sv > 0.0F ? 0 : 2;
            case Face::Door: return frame_.sv > 0.0F ? 2 : 0;
            case Face::East: return frame_.mirror ? 3 : 1;
            case Face::West: return frame_.mirror ? 1 : 3;
        }
        return 0;
    }

    const LabUnit& unit_;
    LabFrame frame_;
    std::uint32_t floor_;
    std::vector<KitPiece>& pieces_;
    std::vector<Box> taken_;
    LabRect room_;
    float y0_{};
    float windowV_{};
    bool table_{false};
    bool bed_{false};
};

// The furniture of a workplace's or a venue's unit (LabInteriorWorkRooms.cpp).
void FurnishWork(Unit& unit, const LabUnit& lab);
// Rows of seats facing -v from `first` back, each `rake` higher than the one before.
void Seats(Unit& unit, float first, float rake);
// The furniture of City Hall's own rooms (LabInteriorCivicRooms.cpp); false for
// any other unit.
bool FurnishCivic(Unit& unit, const LabUnit& lab);
// The furniture of a room of an office zone (LabInteriorOfficeRooms.cpp).
void FurnishOfficeRoom(Unit& unit, const LabUnit& lab, const LabRoom& room);
// A shelf for the supplies of a company's office too small for rooms.
void SupplyShelf(Unit& unit);
// The furniture of a shop of a trade (a boutique, a cafe, a bar, a clinic, an
// arcade) or a mall's food court or street (LabInteriorShops.cpp); false for
// any other unit.
bool FurnishTrade(Unit& unit, const LabUnit& lab);

}  // namespace mechapunk::furnish
