// The furniture of a lab home's interior (LabInterior.hpp), laid out in each
// unit's own frame: u along the street from the end nearer its door, v from
// the door's wall to the far wall (the windows of a home, the back of a
// shop). A piece goes only where it fits, clear of the door and of what is
// already there, so a small unit simply holds less.
//
// - A dorm room: a single bed along the far side, a desk and a chair under
//   the window, a wardrobe and a basin by the door.
// - A studio: a bathroom (shower, toilet, basin) beside the door, a kitchen
//   and fridge along the corridor wall, a table, a double bed against the
//   end wall, a sofa facing a screen.
// - A flat: the same, with a bedroom behind a partition on the last bay
//   (and a second one before it from four bays), a wardrobe in each.
// - A shop: shelves along the back and side walls, a counter by the door.
// - The lobby: benches along its walls and plants by the door.

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

#include "LabInterior.hpp"

namespace mechapunk {
namespace {

using glm::vec3;

enum class Face : std::uint8_t { Window, Door, East, West };  // Where a piece's front looks (local).

struct Box {
    float u0, u1, v0, v1;
    [[nodiscard]] bool Overlaps(const Box& other) const {
        return u0 < other.u1 - 0.01F && other.u0 < u1 - 0.01F && v0 < other.v1 - 0.01F && other.v0 < v1 - 0.01F;
    }
};

class Room {
public:
    Room(const KitParams& p, const LabUnit& unit, std::uint32_t floor, std::vector<KitPiece>& pieces)
        : p_(p), unit_(unit), floor_(floor), pieces_(pieces) {
        width_ = unit.rect.Width();
        depth_ = unit.rect.Depth();
        doorZ_ = unit.doorOnPlusZ ? unit.rect.z1 : unit.rect.z0;
        sv_ = unit.doorOnPlusZ ? -1.0F : 1.0F;
        mirror_ = unit.doorX - unit.rect.x0 > width_ * 0.5F;
        y0_ = (static_cast<float>(floor) * p.floorHeight) + p.slabThickness;
        y1_ = static_cast<float>(floor + 1U) * p.floorHeight;
        door_ = U(unit.doorX - unit.rect.x0);
        // Keep the way in clear.
        taken_.push_back({door_ - 0.6F, door_ + 0.6F, 0.0F, 1.1F});
    }

    [[nodiscard]] float Width() const { return width_; }
    [[nodiscard]] float Depth() const { return depth_; }
    [[nodiscard]] float DoorU() const { return door_; }

    // A piece centred at (u, v), its front toward `face`; `stretch` widens
    // it along its front (kitchens, shelves). False when it does not fit.
    bool Place(Ornament ornament, float u, float v, Face face, float stretch = 0.0F, float lift = 0.0F) {
        const ModelSize size = ModelSizeOf(ornament);
        const float wide = stretch > 0.0F ? stretch : size.width;
        const bool across = face == Face::East || face == Face::West;
        const float halfU = (across ? size.depth : wide) * 0.5F;
        const float halfV = (across ? wide : size.depth) * 0.5F;
        const Box box{u - halfU, u + halfU, v - halfV, v + halfV};
        if (box.u0 < 0.08F || box.u1 > width_ - 0.08F || box.v0 < 0.08F || box.v1 > depth_ - 0.08F ||
            std::ranges::any_of(taken_, [&](const Box& other) { return box.Overlaps(other); })) {
            return false;
        }
        taken_.push_back(box);
        const float y = y0_ + size.lift + lift;
        KitPiece piece = World(box, y, y + size.height, PieceKind::Furniture);
        piece.ornament = ornament;
        piece.facing = Facing(face);
        piece.index = static_cast<std::uint32_t>(pieces_.size() * 2654435761ULL >> 7U) % 97U;
        pieces_.push_back(piece);
        return true;
    }
    // A wall in the unit from (u0, v0) to (u1, v1), storey high.
    void Wall(float u0, float u1, float v0, float v1) {
        pieces_.push_back(World({u0, u1, v0, v1}, y0_, y1_, PieceKind::Partition));
    }
    void Take(const Box& box) { taken_.push_back(box); }

private:
    [[nodiscard]] float U(float u) const { return mirror_ ? width_ - u : u; }
    [[nodiscard]] KitPiece World(const Box& box, float y0, float y1, PieceKind kind) const {
        const float xa = unit_.rect.x0 + U(box.u0);
        const float xb = unit_.rect.x0 + U(box.u1);
        const float za = doorZ_ + (sv_ * box.v0);
        const float zb = doorZ_ + (sv_ * box.v1);
        return {.minimum = {std::min(xa, xb), y0, std::min(za, zb)},
                .maximum = {std::max(xa, xb), y1, std::max(za, zb)},
                .kind = kind,
                .floor = floor_};
    }
    // Quarter turns of the model's front (+z) to where it looks.
    [[nodiscard]] std::uint8_t Facing(Face face) const {
        switch (face) {
            case Face::Window: return sv_ > 0.0F ? 0 : 2;
            case Face::Door: return sv_ > 0.0F ? 2 : 0;
            case Face::East: return mirror_ ? 3 : 1;
            case Face::West: return mirror_ ? 1 : 3;
        }
        return 0;
    }

    const KitParams& p_;
    const LabUnit& unit_;
    std::uint32_t floor_;
    std::vector<KitPiece>& pieces_;
    std::vector<Box> taken_;
    float width_{};
    float depth_{};
    float doorZ_{};
    float sv_{1.0F};
    bool mirror_{false};
    float y0_{};
    float y1_{};
    float door_{};
};

constexpr float kWall = 0.12F;

// A bathroom 2.2 x 2.2 m beside the door: shower, toilet, basin.
void Bathroom(Room& room) {
    const float u0 = room.DoorU() + 0.55F;
    const float u1 = u0 + 2.2F;
    if (u1 > room.Width() - 1.5F || room.Depth() < 4.0F) {
        return;
    }
    const float v1 = 2.2F;
    room.Wall(u0, u0 + kWall, 0.0F, v1);
    room.Wall(u1 - kWall, u1, 0.0F, v1);
    room.Wall(u0, u0 + 0.6F, v1 - kWall, v1);
    room.Wall(u0 + 1.35F, u1, v1 - kWall, v1);
    room.Place(Ornament::Shower, u1 - 0.55F, 0.55F, Face::West);
    room.Place(Ornament::Toilet, u0 + 0.45F, 0.45F, Face::Window);
    room.Place(Ornament::Washbasin, u1 - 0.38F, 1.65F, Face::West);
    room.Take({u0, u1, 0.0F, v1});
    room.Take({u0 + 0.6F, u0 + 1.35F, v1, v1 + 0.8F});  // Its door.
}

// The kitchen along the corridor wall past the bathroom, and the fridge.
void Kitchen(Room& room, float from) {
    const float run = std::min(2.4F, room.Width() - from - 1.0F);
    if (run < 1.2F) {
        return;
    }
    room.Place(Ornament::Kitchen, from + (run * 0.5F), 0.42F, Face::Window, run);
    room.Place(Ornament::Fridge, from + run + 0.4F, 0.45F, Face::Window);
    const float table = from + (run * 0.5F);
    if (room.Place(Ornament::Table, table, 1.95F, Face::Window)) {
        room.Place(Ornament::Chair, table - 0.4F, 2.65F, Face::Door);
        room.Place(Ornament::Chair, table + 0.4F, 2.65F, Face::Door);
    }
}

// Living from u0 to u1. Behind a bedroom's partition at u1: a sofa
// facing a screen on that partition. Without one: a sofa with its back to
// the window, facing a screen on the bathroom's wall.
void Living(Room& room, float u0, float u1, bool partition) {
    const float v = room.Depth() - 1.6F;
    if (partition && room.Place(Ornament::Sofa, u1 - 2.9F, v, Face::East)) {
        room.Place(Ornament::WallScreen, u1 - 0.1F, v, Face::West, 0.0F, 1.0F);
    } else {
        const float middle = room.DoorU() + 1.65F;
        if (room.Depth() >= 4.6F && room.Place(Ornament::Sofa, middle, room.Depth() - 0.6F, Face::Door)) {
            room.Place(Ornament::WallScreen, middle, 2.25F, Face::Window, 0.0F, 1.0F);
        }
    }
    room.Place(Ornament::Plant, u0 + 0.45F, room.Depth() - 0.45F, Face::Door);
}

// A bedroom from u0 to u1: a double bed (single in a narrow room) with its
// head on the end wall, a wardrobe by the corridor wall.
void Bedroom(Room& room, float u0, float u1, bool walled) {
    if (walled) {
        room.Wall(u0 - (kWall * 0.5F), u0 + (kWall * 0.5F), 0.0F, 0.4F);
        room.Wall(u0 - (kWall * 0.5F), u0 + (kWall * 0.5F), 1.3F, room.Depth());
        room.Take({u0 - 0.9F, u0 + 0.9F, 0.35F, 1.35F});  // Its door.
    }
    const float v = room.Depth() - 1.3F;
    if (!room.Place(Ornament::Bed, u1 - 1.2F, v, Face::West)) {
        room.Place(Ornament::BedSingle, u1 - 1.2F, v, Face::West);
    }
    room.Place(Ornament::Wardrobe, (u0 + u1) * 0.5F + 0.4F, 0.4F, Face::Window);
}

void Furnish(const KitParams& p, const LabFloorPlan& plan, const LabUnit& unit, std::vector<KitPiece>& pieces) {
    Room room(p, unit, plan.floor, pieces);
    const float w = room.Width();
    const float d = room.Depth();
    switch (unit.kind) {
        case LabSpace::DormRoom:
            room.Place(Ornament::BedSingle, w - 0.65F, d - 1.2F, Face::Door);
            room.Place(Ornament::Desk, 0.85F, d - 0.45F, Face::Door);
            room.Place(Ornament::Chair, 0.85F, d - 1.15F, Face::Window);
            room.Place(Ornament::Wardrobe, w - 0.45F, 0.8F, Face::West);
            room.Place(Ornament::Washbasin, w * 0.5F + 0.4F, 0.35F, Face::Window);
            break;
        case LabSpace::Studio: {
            Bathroom(room);
            Kitchen(room, room.DoorU() + 2.9F);
            Bedroom(room, w - 2.6F, w, false);
            Living(room, 0.2F, w - 2.6F, false);
            break;
        }
        case LabSpace::Flat: {
            // Bedrooms on the last bay or two (bay lines inside the unit).
            std::vector<float> lines;
            for (const float line : plan.bayLines) {
                const float u = line - unit.rect.x0;
                if (u > 0.5F && u < w - 0.5F) {
                    lines.push_back(room.DoorU() < w * 0.5F ? u : w - u);
                }
            }
            std::ranges::sort(lines);
            const float last = lines.empty() ? w - 3.5F : lines.back();
            Bathroom(room);
            Kitchen(room, room.DoorU() + 2.9F);
            Bedroom(room, last, w, true);
            float living = last;
            if (unit.bays >= 4 && lines.size() >= 2) {
                living = lines.at(lines.size() - 2);
                Bedroom(room, living, last, true);
            }
            Living(room, 0.2F, living, true);
            break;
        }
        case LabSpace::Shop: {
            for (float u = 1.1F; u + 0.9F < w; u += 1.9F) {
                room.Place(Ornament::ShopShelf, u, d - 0.35F, Face::Door);
            }
            for (float v = 2.6F; v + 1.0F < d - 0.8F; v += 1.9F) {
                room.Place(Ornament::ShopShelf, 0.35F, v, Face::East);
            }
            room.Place(Ornament::ShopCounter, w - 1.3F, 1.8F, Face::Door);
            room.Place(Ornament::Plant, 0.45F, 0.45F, Face::Window);
            break;
        }
        case LabSpace::Lobby:
            room.Place(Ornament::Bench, 0.4F, d * 0.5F, Face::East);
            room.Place(Ornament::Bench, w - 0.4F, d * 0.5F, Face::West);
            room.Place(Ornament::Plant, 0.45F, 0.5F, Face::Window);
            room.Place(Ornament::Plant, w - 0.45F, 0.5F, Face::Window);
            break;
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
