// The furniture of an office floor's rooms (LabInteriorOffices.cpp): desks in
// team bays and private offices, meeting rooms, kitchens and toilets, laid out
// with the placer of LabFurnish.hpp. A room opens to any side, so its pieces
// are set by how far along it (a) and how far in from its door (b) they stand.
// REQ-317

#include <algorithm>
#include <cstdint>

#include "LabFurnish.hpp"

namespace mechapunk::furnish {
namespace {

// Of twelve cartons each: what the staff of a floor uses in a few days.
constexpr int kPantryShelves = 3;

class Room {
public:
    Room(Unit& unit, const LabRect& r, const LabDoor& door, bool open) : unit_(unit), r_(r), alongX_(door.dv != 0.0F), low_(door.du + door.dv < 0.0F) {
        if (open) {
            return;
        }
        // The way in stays clear; a bay is open right across.
        const float a = alongX_ ? door.u - r.x0 : door.v - r.z0;
        const float u0 = alongX_ ? r.x0 + a - 0.5F : low_ ? r.x0 : r.x1 - 1.0F;
        const float v0 = alongX_ ? (low_ ? r.z0 : r.z1 - 1.0F) : r.z0 + a - 0.5F;
        unit.Keep(u0, u0 + 1.0F, v0, v0 + 1.0F);
    }
    [[nodiscard]] float Wide() const { return alongX_ ? r_.Width() : r_.Depth(); }
    [[nodiscard]] float Deep() const { return alongX_ ? r_.Depth() : r_.Width(); }

    // Face::Window looks away from the door, Face::East along the room.
    bool Put(Ornament ornament, float a, float b, Face face, float stretch = 0.0F, float lift = 0.0F) {
        const float in = low_ ? b : Deep() - b;
        const Face away = alongX_ ? (low_ ? Face::Window : Face::Door) : (low_ ? Face::East : Face::West);
        const Face back = alongX_ ? (low_ ? Face::Door : Face::Window) : (low_ ? Face::West : Face::East);
        const Face looks = face == Face::Window ? away
                           : face == Face::Door ? back
                           : face == Face::East ? (alongX_ ? Face::East : Face::Window)
                                                : (alongX_ ? Face::West : Face::Door);
        return unit_.Place(ornament, r_.x0 + (alongX_ ? a : in), r_.z0 + (alongX_ ? in : a), looks, stretch, lift);
    }

private:
    Unit& unit_;
    LabRect r_;
    bool alongX_;
    bool low_;
};

// Pods of four desks, two facing two, a chair at each.
void Team(Room& room) {
    const auto count = [](float length, float span, float pitch) {
        return length < span ? 0 : static_cast<int>((length - span) / pitch) + 1;
    };
    int na = count(room.Wide(), 3.1F, 3.55F);
    int nb = count(room.Deep(), 2.85F, 3.5F);
    const int turnedA = count(room.Wide(), 2.85F, 3.0F);
    const int turnedB = count(room.Deep(), 3.1F, 3.55F);
    const bool turned = turnedA * turnedB > na * nb;
    if (turned) {
        na = turnedA;
        nb = turnedB;
    }
    for (int ib = 0; ib < nb; ++ib) {
        for (int ia = 0; ia < na; ++ia) {
            const float a = room.Wide() * (static_cast<float>(ia) + 0.5F) / static_cast<float>(na);
            const float b = room.Deep() * (static_cast<float>(ib) + 0.5F) / static_cast<float>(nb);
            for (const float db : {-0.72F, 0.72F}) {
                if (turned && room.Put(Ornament::Desk, a - 0.33F, b + db, Face::West)) {
                    room.Put(Ornament::Chair, a - 1.0F, b + db, Face::East);
                }
                if (turned && room.Put(Ornament::Desk, a + 0.33F, b + db, Face::East)) {
                    room.Put(Ornament::Chair, a + 1.0F, b + db, Face::West);
                }
            }
            if (turned) {
                continue;
            }
            for (const float da : {-0.72F, 0.72F}) {
                if (room.Put(Ornament::Desk, a + da, b - 0.33F, Face::Door)) {
                    room.Put(Ornament::Chair, a + da, b - 1.0F, Face::Window);
                }
                if (room.Put(Ornament::Desk, a + da, b + 0.33F, Face::Window)) {
                    room.Put(Ornament::Chair, a + da, b + 1.0F, Face::Door);
                }
            }
        }
    }
    room.Put(Ornament::Plant, 0.4F, room.Deep() - 0.4F, Face::Door);
}

// A desk facing the door, a chair for a visitor.
void Cabinet(Room& room) {
    const float a = room.Wide() * 0.5F;
    const float desk = room.Deep() - 1.75F;
    if (room.Put(Ornament::Desk, a, desk, Face::Door)) {
        room.Put(Ornament::Chair, a, desk + 0.7F, Face::Door);
        room.Put(Ornament::Chair, a, desk - 0.75F, Face::Window);
    }
    room.Put(Ornament::Plant, 0.4F, room.Deep() - 0.4F, Face::Door);
}

// A table for six, and a screen on a side wall.
void Meeting(Room& room) {
    const float a = room.Wide() * 0.5F;
    const float b = (room.Deep() * 0.5F) + 0.35F;
    for (const float db : {-0.45F, 0.45F}) {
        room.Put(Ornament::Table, a, b + db, Face::East);
    }
    for (const float db : {-0.75F, 0.0F, 0.75F}) {
        room.Put(Ornament::Chair, a - 0.75F, b + db, Face::East);
        room.Put(Ornament::Chair, a + 0.75F, b + db, Face::West);
    }
    room.Put(Ornament::WallScreen, 0.1F, b, Face::East, 0.0F, 1.0F);
}

// Shelves for the office's supplies, along the sides and the back, where
// nothing else stands. REQ-339
void Shelves(Room& room, int most) {
    constexpr float kHalf = 0.9F;
    constexpr float kOff = 0.32F;
    for (float b = room.Deep() - kHalf - 0.1F; b > kHalf && most > 0; b -= 0.3F) {
        most -= room.Put(Ornament::ShopShelf, room.Wide() - kOff, b, Face::West) ? 1 : 0;
        most -= most > 0 && room.Put(Ornament::ShopShelf, kOff, b, Face::East) ? 1 : 0;
    }
    for (float a = kHalf + 0.1F; a < room.Wide() - kHalf && most > 0; a += 0.3F) {
        most -= room.Put(Ornament::ShopShelf, a, room.Deep() - kOff, Face::Door) ? 1 : 0;
    }
}

// A kitchen run and a fridge along the back, or along a side where the back
// is windows; a table for four.
void Pantry(Room& room) {
    const float run = std::min(3.0F, room.Wide() - 1.2F);
    float a = room.Wide() * 0.5F;
    float b = 1.9F;
    if (room.Put(Ornament::Kitchen, 0.15F + (run * 0.5F), room.Deep() - 0.42F, Face::Door, run)) {
        room.Put(Ornament::Fridge, 0.15F + run + 0.45F, room.Deep() - 0.47F, Face::Door);
    } else {
        const float side = std::min(2.4F, room.Deep() - 2.0F);
        room.Put(Ornament::Kitchen, 0.42F, 1.0F + (side * 0.5F), Face::East, side);
        a += 0.4F;
        b = room.Deep() * 0.55F;
    }
    if (room.Put(Ornament::Table, a, b, Face::Window)) {
        for (const float da : {-0.4F, 0.4F}) {
            room.Put(Ornament::Chair, a + da, b - 0.65F, Face::Window);
            room.Put(Ornament::Chair, a + da, b + 0.65F, Face::Door);
        }
    }
}

// A toilet in each cubicle along the back, basins on the side wall.
void Toilets(Room& room) {
    const int cubicles = static_cast<int>(room.Wide() - 1.0F);
    for (int index = 0; index < cubicles; ++index) {
        room.Put(Ornament::Toilet, static_cast<float>(index) + 0.5F, room.Deep() - 0.45F, Face::Door);
    }
    for (const float b : {0.6F, 1.4F}) {
        room.Put(Ornament::Washbasin, room.Wide() - 0.34F, b, Face::West);
    }
}

}  // namespace

// REQ-339
void SupplyShelf(Unit& unit) {
    if (!unit.Lab().supplies) {
        return;
    }
    // Beside the ways along the zone's inner sides, never at the windows.
    const LabRect& r = unit.Room();
    for (const float off : {0.35F, 1.2F}) {
        for (float u = r.x0 + 1.0F; u + 0.9F < r.x1; u += 0.5F) {
            if (unit.Place(Ornament::ShopShelf, u, r.z1 - off, Face::Door) || unit.Place(Ornament::ShopShelf, u, r.z0 + off, Face::Window)) {
                return;
            }
        }
        for (float v = r.z0 + 1.0F; v + 0.9F < r.z1; v += 0.5F) {
            if (unit.Place(Ornament::ShopShelf, r.x1 - off, v, Face::West) || unit.Place(Ornament::ShopShelf, r.x0 + off, v, Face::East)) {
                return;
            }
        }
    }
}

void FurnishOfficeRoom(Unit& unit, const LabUnit& lab, const LabRoom& room) {
    const auto index = static_cast<int>(&room - lab.rooms.data());
    const auto door = std::ranges::find(lab.doors, index, &LabDoor::from);
    if (door == lab.doors.end()) {
        return;
    }
    Room placer(unit, room.local, *door, room.kind == LabRoomKind::TeamBay);
    // An office without a kitchen keeps its supplies by its desks.
    const int byDesks = lab.supplies && !std::ranges::contains(lab.rooms, LabRoomKind::Pantry, &LabRoom::kind) ? 1 : 0;
    switch (room.kind) {
        case LabRoomKind::TeamBay:
            Team(placer);
            Shelves(placer, byDesks);
            break;
        case LabRoomKind::Cabinet:
            Cabinet(placer);
            Shelves(placer, byDesks);
            break;
        case LabRoomKind::MeetingRoom:
            Meeting(placer);
            Shelves(placer, byDesks);
            break;
        case LabRoomKind::Pantry:
            Pantry(placer);
            if (lab.supplies) {
                Shelves(placer, kPantryShelves);
            }
            break;
        case LabRoomKind::Toilets: Toilets(placer); break;
        default: break;
    }
}

}  // namespace mechapunk::furnish
