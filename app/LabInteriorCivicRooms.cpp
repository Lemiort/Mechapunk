// REQ-304
// City Hall's own rooms (CityHallPlan.hpp): the entrance hall with its grand
// stair and galleries, the counters beside it, the mayor's office, the council
// chamber and the ceremony hall. What is painted stays whole when its floor is
// opened, so a hall is seen to its full height.

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

#include "LabFurnish.hpp"
#include "LabInterior.hpp"
#include "mechapunk/sim/architect/CityHallPlan.hpp"

namespace mechapunk {
namespace furnish {
namespace {

// The emblem on the wall at `v`, facing the room, `r` from its middle to its rim.
void Hang(Unit& unit, float u, float v, float y, float r) {
    unit.Painted(u - r, u + r, v, v + 0.25F, y - r, y + r, Paint::Gold);
    unit.Last().ornament = Ornament::Emblem;
}

// A long banner down a side wall: red, with a stripe of gold.
void Banner(Unit& unit, float u, float out, float v, float y0, float y1) {
    unit.Painted(std::min(u, u + out), std::max(u, u + out), v - 1.1F, v + 1.1F, y0, y1, Paint::Red);
    const float from = u + out;
    const float to = from + (out * 0.4F);
    unit.Painted(std::min(from, to), std::max(from, to), v - 0.25F, v + 0.25F, y0, y1, Paint::Gold);
}

// Lamps and, for ceremonies, banners along both side walls, clear of the doors.
// Low enough to stand well when the walls are cut away.
void SideWalls(Unit& unit, float from, bool banners) {
    const LabRect& r = unit.Room();
    int index = 0;
    for (float v = r.z0 + from; v + 1.5F < r.z1; v += 6.0F, ++index) {
        for (const float side : {1.0F, -1.0F}) {
            const float u = side > 0.0F ? r.x0 + 0.22F : r.x1 - 0.22F;
            if (banners && index % 2 == 0) {
                Banner(unit, u, side * 0.08F, v, 0.6F, 6.6F);
            } else {
                const float a = u;
                const float b = u + (side * 0.12F);
                unit.Painted(std::min(a, b), std::max(a, b), v - 0.12F, v + 0.12F, 0.4F, 3.0F, Paint::WarmLight);
            }
        }
    }
}

// The councillors on two steps, the speaker over them under the emblem, and
// the public in rows rising to the back.
void Council(Unit& unit) {
    const LabRect& r = unit.Room();
    const float mid = (r.x0 + r.x1) * 0.5F;
    const float top = std::min(unit.Lab().height, 10.0F);
    unit.Painted(r.x0 + 3.0F, r.x1 - 3.0F, r.z0 + 0.1F, r.z0 + 0.5F, 0.0F, top, Paint::Panel);
    unit.Painted(mid - 5.0F, mid + 5.0F, r.z0 + 0.5F, r.z0 + 0.6F, 2.2F, top - 1.0F, Paint::Red);
    Hang(unit, mid, r.z0 + 0.6F, top * 0.62F, 2.6F);
    constexpr float kStep = 0.45F;
    unit.Painted(mid - 4.0F, mid + 4.0F, r.z0 + 0.6F, r.z0 + 3.6F, 0.0F, 3.0F * kStep, Paint::PanelLight);
    unit.Painted(mid - 10.0F, mid + 10.0F, r.z0 + 3.6F, r.z0 + 6.4F, 0.0F, 2.0F * kStep, Paint::PanelLight);
    unit.Painted(mid - 12.0F, mid + 12.0F, r.z0 + 6.4F, r.z0 + 9.2F, 0.0F, kStep, Paint::PanelLight);
    unit.Painted(mid - 12.0F, mid + 12.0F, r.z0 + 9.2F, r.z0 + 9.26F, 0.0F, kStep, Paint::Gold);
    const auto row = [&](float v, float half, float lift) {
        for (float u = mid - half; u <= mid + half + 0.01F; u += 2.0F) {
            if (unit.Place(Ornament::Desk, u, v + 1.0F, Face::Window, 0.0F, lift)) {
                unit.Place(Ornament::Chair, u, v + 0.25F, Face::Window, 0.0F, lift);
            }
        }
    };
    row(r.z0 + 1.8F, 1.0F, 3.0F * kStep);
    row(r.z0 + 4.5F, 9.0F, 2.0F * kStep);
    row(r.z0 + 7.3F, 11.0F, kStep);
    SideWalls(unit, 3.0F, false);
    Seats(unit, 14.0F, 0.16F);
}

// A stage under the emblem, a carpet down a wide aisle, seats on both sides and
// banners down the walls.
void Ceremony(Unit& unit) {
    const LabRect r = unit.Room();
    const float mid = (r.x0 + r.x1) * 0.5F;
    const float top = std::min(unit.Lab().height, 12.0F);
    constexpr float kStage = 1.0F;
    unit.Painted(r.x0 + 2.0F, r.x1 - 2.0F, r.z0 + 0.1F, r.z0 + 0.4F, 0.0F, top, Paint::Red);
    unit.Painted(r.x0 + 3.0F, r.x1 - 3.0F, r.z0 + 0.4F, r.z0 + 11.0F, 0.0F, kStage, Paint::PanelLight);
    unit.Painted(r.x0 + 3.0F, r.x1 - 3.0F, r.z0 + 11.0F, r.z0 + 11.08F, 0.0F, kStage, Paint::Gold);
    for (int step = 0; step < 4; ++step) {
        const float out = static_cast<float>(4 - step) * 0.4F;
        unit.Painted(mid - 2.0F, mid + 2.0F, r.z0 + 11.08F, r.z0 + 11.08F + out, 0.0F, static_cast<float>(step + 1) * 0.2F, Paint::PanelLight);
    }
    Hang(unit, mid, r.z0 + 0.4F, top * 0.6F, 3.4F);
    for (const float side : {-1.0F, 1.0F}) {
        const float a = mid + (side * 11.2F);
        unit.Painted(a - 1.2F, a + 1.2F, r.z0 + 0.6F, r.z0 + 0.9F, 0.0F, top - 1.0F, Paint::Panel);
        unit.Painted(a - 0.12F, a + 0.12F, r.z0 + 0.9F, r.z0 + 1.0F, 1.5F, top - 2.0F, Paint::WarmLight);
        unit.Place(Ornament::Plant, mid + (side * 9.0F), r.z0 + 9.8F, Face::Window, 0.0F, kStage);
    }
    unit.Painted(mid - 1.5F, mid + 1.5F, r.z0 + 12.7F, r.z1 - 1.0F, 0.0F, 0.04F, Paint::Red);
    SideWalls(unit, 14.0F, true);
    for (const LabRect& half : {LabRect{r.x0 - 1.0F, mid - 0.4F, r.z0, r.z1}, LabRect{mid + 0.4F, r.x1 + 1.0F, r.z0, r.z1}}) {
        unit.In(half);
        Seats(unit, 16.0F, 0.0F);
    }
    unit.In(r);
}

// Counters down the side of the entrance hall, clerks behind them and benches
// for those who wait. The wing west of the entrance looks east.
void Counters(Unit& unit) {
    const LabRect& r = unit.Room();
    const bool west = unit.Lab().rect.x0 < kCityHallEntrance.x0;
    const Face face = west ? Face::East : Face::West;
    const float at = west ? r.x1 - 9.0F : r.x0 + 9.0F;
    const float to = west ? 1.0F : -1.0F;
    const float pitch = (r.Depth() - 3.0F) / static_cast<float>(kCityHallCounters);
    for (std::uint32_t index = 0; index < kCityHallCounters; ++index) {
        const float v = r.z0 + 1.5F + ((static_cast<float>(index) + 0.5F) * pitch);
        unit.Place(Ornament::ShopCounter, at, v, face);
        if (index % 2 == 0) {
            unit.Place(Ornament::Bench, at + (to * 5.0F), v, west ? Face::West : Face::East);
        }
    }
    // A lit board over them.
    unit.Painted(at - 0.1F, at + 0.1F, r.z0 + 1.5F, r.z1 - 1.5F, 2.35F, 2.6F, Paint::WarmLight);
    // Desks behind, for the papers.
    for (float v = r.z0 + 3.0F; v + 2.0F < r.z1; v += 4.0F) {
        for (float u = 4.0F; u < 13.0F; u += 5.0F) {
            const float across = west ? r.x0 + u : r.x1 - u;
            if (unit.Place(Ornament::Desk, across, v, Face::Window)) {
                unit.Place(Ornament::Chair, across, v + 0.75F, Face::Door);
            }
        }
    }
}

// One desk at the end of a carpet, sofas, and the emblem on the wall.
void Mayor(Unit& unit) {
    const LabRect& r = unit.Room();
    const float mid = (r.x0 + r.x1) * 0.5F;
    unit.Painted(mid - 1.2F, mid + 1.2F, r.z0 + 0.4F, r.z1 - 5.4F, 0.0F, 0.04F, Paint::Red);
    unit.Painted(mid - 5.0F, mid + 5.0F, r.z1 - 5.4F, r.z1 - 1.0F, 0.0F, 0.2F, Paint::PanelLight);
    for (const float du : {-0.75F, 0.75F}) {
        unit.Place(Ornament::Desk, mid + du, r.z1 - 3.6F, Face::Door, 0.0F, 0.2F);
    }
    unit.Place(Ornament::Chair, mid, r.z1 - 2.6F, Face::Door, 0.0F, 0.2F);
    for (const float side : {-1.0F, 1.0F}) {
        unit.Place(Ornament::Chair, mid + (side * 0.9F), r.z1 - 6.4F, Face::Window);
        unit.Place(Ornament::Plant, mid + (side * 4.2F), r.z1 - 1.8F, Face::Door, 0.0F, 0.2F);
        // A place to talk on one side, a table for the council's heads on the other.
        const float at = mid + (side * 9.0F);
        if (side < 0.0F) {
            unit.Place(Ornament::Sofa, at, r.z0 + 6.0F, Face::Window);
            unit.Place(Ornament::Table, at, r.z0 + 8.0F, Face::Window);
            unit.Place(Ornament::Sofa, at, r.z0 + 10.0F, Face::Door);
        } else {
            for (const float dv : {-1.6F, -0.8F, 0.0F, 0.8F, 1.6F}) {
                unit.Place(Ornament::Table, at, r.z0 + 8.0F + dv, Face::East);
                unit.Place(Ornament::Chair, at - 0.8F, r.z0 + 8.0F + dv, Face::East);
                unit.Place(Ornament::Chair, at + 0.8F, r.z0 + 8.0F + dv, Face::West);
            }
        }
        const float wall = side < 0.0F ? r.x0 + 0.22F : r.x1 - 0.32F;
        for (float v = r.z0 + 3.0F; v + 1.0F < r.z1; v += 5.0F) {
            unit.Painted(wall, wall + 0.1F, v - 0.1F, v + 0.1F, 0.3F, 2.6F, Paint::WarmLight);
        }
    }
    Hang(unit, mid - 5.0F, r.z0 + 0.2F, 1.5F, 1.0F);
}

// The entrance hall: a carpet from the doors to the stair, pillars and benches.
void Entrance(Unit& unit) {
    const LabRect& r = unit.Room();
    const LabRect& lot = unit.Lab().rect;
    const float foot = kGrandStair.flight.z1 - lot.z0;
    const float mid = ((kGrandStair.flight.x0 + kGrandStair.flight.x1) * 0.5F) - lot.x0;
    unit.Keep(kGrandStair.flight.x0 - lot.x0 - 0.5F, kGrandStair.pastX - lot.x0 + 1.0F, 0.0F, r.z1);
    unit.Painted(mid - 2.0F, mid + 2.0F, foot, r.z1 - 1.0F, 0.0F, 0.04F, Paint::Red);
    for (const float side : {-1.0F, 1.0F}) {
        const float out = side < 0.0F ? r.x0 + 1.4F : r.x1 - 1.4F;
        for (float v = foot + 0.5F; v + 1.0F < r.z1; v += 4.5F) {
            unit.Painted(out - 0.45F, out + 0.45F, v - 0.45F, v + 0.45F, 0.0F, 0.5F, Paint::Gold);
            unit.Block(out - 0.35F, out + 0.35F, v - 0.35F, v + 0.35F, 0.5F, unit.Lab().height, PieceKind::Slab);
            unit.Keep(out - 0.45F, out + 0.45F, v - 0.45F, v + 0.45F);
        }
        for (float v = foot + 2.7F; v + 1.0F < r.z1; v += 4.5F) {
            unit.Place(Ornament::Bench, out, v, side < 0.0F ? Face::East : Face::West);
            unit.Place(Ornament::Plant, out - (side * 1.6F), v, Face::Door);
        }
    }
}

}  // namespace

bool FurnishCivic(Unit& unit, const LabUnit& lab) {
    switch (lab.kind) {
        case LabSpace::PublicHall: Entrance(unit); return true;
        case LabSpace::CouncilChamber: Council(unit); return true;
        case LabSpace::CeremonyHall: Ceremony(unit); return true;
        case LabSpace::MayorOffice: Mayor(unit); return true;
        case LabSpace::Counters: Counters(unit); return true;
        default: return false;
    }
}

}  // namespace furnish

void BuildGrandStair(const KitParams& params, std::vector<KitPiece>& pieces) {
    const auto level = [&](std::uint32_t floor) { return (static_cast<float>(floor) * params.floorHeight) + params.slabThickness; };
    const auto add = [&](std::uint32_t floor, glm::vec3 low, glm::vec3 high, PieceKind kind, Paint paint = Paint::OfKind) {
        KitPiece piece{.minimum = low, .maximum = high, .kind = kind, .floor = floor};
        piece.paint = paint;
        pieces.push_back(piece);
    };
    // A rail from one point to another, along x or z, its posts a meter apart.
    const auto rail = [&](std::uint32_t floor, float x0, float x1, float z0, float z1, float y, PieceKind kind) {
        constexpr float kHalf = 0.04F;
        add(floor, {x0 - kHalf, y + 0.95F, z0 - kHalf}, {x1 + kHalf, y + 1.05F, z1 + kHalf}, kind, Paint::Gold);
        const float length = std::max(x1 - x0, z1 - z0);
        const int posts = std::max(1, static_cast<int>(std::lround(length)));
        for (int post = 0; post <= posts; ++post) {
            const float t = static_cast<float>(post) / static_cast<float>(posts);
            const float x = x0 + ((x1 - x0) * t);
            const float z = z0 + ((z1 - z0) * t);
            add(floor, {x - 0.03F, y, z - 0.03F}, {x + 0.03F, y + 0.95F, z + 0.03F}, kind, Paint::Dark);
        }
    };
    const GrandStair& stair = kGrandStair;
    const float rise = params.floorHeight / static_cast<float>(stair.risers);
    constexpr PieceKind kWhole = PieceKind::Furniture;
    const float mid = (stair.flight.x0 + stair.flight.x1) * 0.5F;
    // The wide flight, solid to the floor, a carpet down its middle.
    for (int step = 0; step < stair.risers; ++step) {
        const float z1 = stair.flight.z1 - (static_cast<float>(step) * stair.tread);
        const float z0 = z1 - stair.tread;
        const float top = level(0) + (static_cast<float>(step + 1) * rise);
        add(0, {stair.flight.x0, level(0), z0}, {stair.flight.x1, top, z1}, kWhole, Paint::PanelLight);
        add(0, {mid - 2.0F, top, z0}, {mid + 2.0F, top + 0.03F, z1 + 0.03F}, kWhole, Paint::Red);
        for (const float x : {stair.flight.x0 + 0.1F, stair.flight.x1 - 0.1F}) {
            rail(0, x, x, z0, z1, top, kWhole);
        }
    }
    // The landing, open under it for those who walk to the lifts.
    const float first = level(1);
    add(0, {stair.landing.x0, first - 0.35F, stair.landing.z0}, {stair.landing.x1, first, stair.landing.z1}, kWhole, Paint::PanelLight);
    add(1, {mid - 2.0F, first, stair.landing.z0}, {mid + 2.0F, first + 0.03F, stair.landing.z1}, kWhole, Paint::Red);
    // A flight to each side, up to the second floor's galleries.
    for (const LabRect& side : {stair.west, stair.east}) {
        const bool west = side.x0 < mid;
        for (int step = 0; step < stair.risers; ++step) {
            const float near = static_cast<float>(step) * stair.tread;
            const float x0 = west ? side.x1 - near - stair.tread : side.x0 + near;
            const float top = first + (static_cast<float>(step + 1) * rise);
            add(1, {x0, top - 0.4F, side.z0}, {x0 + stair.tread, top, side.z1}, kWhole, Paint::PanelLight);
            for (const float z : {side.z0 + 0.1F, side.z1 - 0.1F}) {
                rail(1, x0, x0 + stair.tread, z, z, top, kWhole);
            }
        }
        const float second = level(2);
        const LabRect head = west ? LabRect{kCityHallEntrance.x0, side.x0, side.z0, side.z1}
                                  : LabRect{side.x1, kCityHallEntrance.x1, side.z0, side.z1};
        add(1, {head.x0, second - 0.35F, head.z0}, {head.x1, second, head.z1}, kWhole, Paint::PanelLight);
        rail(2, head.x0, head.x1, head.z0 + 0.1F, head.z0 + 0.1F, second, PieceKind::Rail);
        rail(2, head.x0, head.x1, head.z1 - 0.1F, head.z1 - 0.1F, second, PieceKind::Rail);
    }
    // The emblem hangs over the landing on a panel the height of two floors.
    const float low = level(2) + 0.2F;
    const float high = level(kCityHallEntranceFloors) - 0.8F;
    const float back = stair.landing.z0 + 0.1F;
    add(1, {stair.landing.x0 - 1.0F, low, back - 0.1F}, {stair.landing.x1 + 1.0F, high, back + 0.1F}, kWhole, Paint::Panel);
    const float reach = (high - low) * 0.47F;
    const float middle = (low + high) * 0.5F;
    add(1, {mid - reach, middle - reach, back + 0.1F}, {mid + reach, middle + reach, back + 0.4F}, kWhole, Paint::Gold);
    pieces.back().ornament = Ornament::Emblem;
    // Rails round the galleries, open where the stair comes up.
    const LabRect& hall = kCityHallEntrance;
    for (std::uint32_t floor = 1; floor < kCityHallEntranceFloors; ++floor) {
        const float y = level(floor);
        const float from = floor == 2 ? stair.landing.z1 : hall.z0;
        for (const float x : {hall.x0 - 0.1F, hall.x1 + 0.1F}) {
            rail(floor, x, x, from, hall.z1 - params.wallThickness, y, PieceKind::Rail);
        }
        if (floor == 1) {
            rail(floor, hall.x0, stair.landing.x0, hall.z0 - 0.1F, hall.z0 - 0.1F, y, PieceKind::Rail);
            rail(floor, stair.landing.x1, hall.x1, hall.z0 - 0.1F, hall.z0 - 0.1F, y, PieceKind::Rail);
        } else {
            rail(floor, hall.x0, hall.x1, hall.z0 - 0.1F, hall.z0 - 0.1F, y, PieceKind::Rail);
        }
    }
}

}  // namespace mechapunk
