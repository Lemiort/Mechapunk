// The furniture of shops of every trade and of a mall's common parts
// (LabInterior.hpp), laid out with the placer of LabFurnish.hpp in the
// unit's frame: u across its front, v from the front (where it opens) to
// its back wall. A boutique's shelves; a cafe's counter before
// its back bar and small tables; a bar's stools along it; a food kiosk's
// counter with the kitchen behind; the food court's tables; benches and
// plants down a mall's street; an arcade's machines, a repair shop's
// workbenches, a clinic's beds and a charging bay's posts.

#include <cmath>

#include "LabFurnish.hpp"

namespace mechapunk::furnish {
namespace {

// Calls put(u, v) on a grid pitchU by pitchV over u0..u1, v0..v1, centred.
template <typename Put>
void Rows(float u0, float u1, float v0, float v1, float pitchU, float pitchV, Put put) {
    const int nu = std::max(0, static_cast<int>(std::floor((u1 - u0) / pitchU)));
    const int nv = std::max(0, static_cast<int>(std::floor((v1 - v0) / pitchV)));
    const float su = u0 + ((u1 - u0 - (static_cast<float>(nu) * pitchU)) * 0.5F) + (pitchU * 0.5F);
    const float sv = v0 + ((v1 - v0 - (static_cast<float>(nv) * pitchV)) * 0.5F) + (pitchV * 0.5F);
    for (int iv = 0; iv < nv; ++iv) {
        for (int iu = 0; iu < nu; ++iu) {
            put(su + (static_cast<float>(iu) * pitchU), sv + (static_cast<float>(iv) * pitchV));
        }
    }
}

// Shelves along the back wall, a counter before them, more shelves back to
// back on the floor, a plant by the front. What is on them is the shop's own.
// REQ-334
void Boutique(Unit& unit) {
    const LabRect& r = unit.Room();
    unit.PlaceShelves();
    unit.Place(Ornament::ShopCounter, r.x1 - 1.4F, r.z1 - 2.0F, Face::Door) ||
        unit.Place(Ornament::ShopCounter, (r.x0 + r.x1) * 0.5F, r.z1 - 2.0F, Face::Door);
    unit.Place(Ornament::Plant, r.x0 + 0.45F, r.z0 + 0.45F, Face::Window);
}

// A counter across the back before the back bar; at a bar stools along
// it; small tables with two chairs each in front.
void Cafe(Unit& unit, bool bar) {
    const LabRect& r = unit.Room();
    const float middle = (r.x0 + r.x1) * 0.5F;
    unit.Place(Ornament::BarShelf, middle, r.z1 - 0.3F, Face::Door);
    const float counter = r.z1 - 1.9F;
    if (unit.Place(Ornament::BarCounter, middle, counter, Face::Door) && bar) {
        for (const float du : {-1.2F, -0.4F, 0.4F, 1.2F}) {
            unit.Place(Ornament::Stool, middle + du, counter - 0.75F, Face::Window);
        }
    }
    const float back = counter - (bar ? 1.4F : 0.8F);
    Rows(r.x0 + 0.3F, r.x1 - 0.3F, r.z0 + 1.2F, back, 2.1F, bar ? 2.4F : 1.8F, [&](float u, float v) {
        if (unit.Place(Ornament::CafeTable, u, v, Face::Door)) {
            unit.Place(Ornament::Chair, u - 0.64F, v, Face::East);
            unit.Place(Ornament::Chair, u + 0.64F, v, Face::West);
        }
    });
    unit.Place(Ornament::Plant, r.x0 + 0.45F, r.z0 + 0.45F, Face::Window);
}

// The serving counter at the front, the kitchen along the back.
void Kiosk(Unit& unit) {
    const LabRect& r = unit.Room();
    const ModelSize counter = ModelSizeOf(Ornament::FoodCounter);
    unit.Place(Ornament::FoodCounter, r.x1 - 0.1F - (counter.width * 0.5F), r.z0 + 0.1F + (counter.depth * 0.5F), Face::Door);
    unit.Place(Ornament::Kitchen, (r.x0 + r.x1) * 0.5F, r.z1 - 0.33F, Face::Door, r.Width() - 1.6F);
    unit.Place(Ornament::Fridge, r.x0 + 0.45F, r.z1 - 0.4F, Face::Door);
}

// Tables for four over the floor, plants at the corners.
void FoodCourt(Unit& unit) {
    const LabRect& r = unit.Room();
    Rows(r.x0 + 1.0F, r.x1 - 1.0F, r.z0 + 1.0F, r.z1 - 1.0F, 2.8F, 2.8F, [&](float u, float v) {
        if (unit.Place(Ornament::CafeTable, u, v, Face::Door)) {
            unit.Place(Ornament::Chair, u - 0.64F, v, Face::East);
            unit.Place(Ornament::Chair, u + 0.64F, v, Face::West);
            unit.Place(Ornament::Chair, u, v - 0.64F, Face::Window);
            unit.Place(Ornament::Chair, u, v + 0.64F, Face::Door);
        }
    });
    unit.Place(Ornament::Plant, r.x0 + 1.0F, r.z0 + 1.0F, Face::Window);
    unit.Place(Ornament::Plant, r.x1 - 1.0F, r.z1 - 1.0F, Face::Door);
}

// Benches back to back down the middle, a plant between each pair.
void Concourse(Unit& unit) {
    const LabRect& r = unit.Room();
    const bool along = r.Width() >= r.Depth();
    const float length = along ? r.Width() : r.Depth();
    const float middle = along ? (r.z0 + r.z1) * 0.5F : (r.x0 + r.x1) * 0.5F;
    if ((along ? r.Depth() : r.Width()) < 5.0F) {
        return;  // Too narrow to sit in.
    }
    for (float t = 6.0F; t + 4.0F < length; t += 12.0F) {
        const float at = (along ? r.x0 : r.z0) + t;
        if (along) {
            unit.Place(Ornament::Bench, at, middle - 0.3F, Face::Door);
            unit.Place(Ornament::Bench, at, middle + 0.3F, Face::Window);
            unit.Place(Ornament::Plant, at + 2.0F, middle, Face::Door);
        } else {
            unit.Place(Ornament::Bench, middle - 0.3F, at, Face::West);
            unit.Place(Ornament::Bench, middle + 0.3F, at, Face::East);
            unit.Place(Ornament::Plant, middle, at + 2.0F, Face::Door);
        }
    }
}

// Pieces along both side walls from `first` back, their fronts to the middle.
void AlongSides(Unit& unit, Ornament ornament, float first, float pitch) {
    const LabRect& r = unit.Room();
    const ModelSize size = ModelSizeOf(ornament);
    const float off = (size.depth * 0.5F) + 0.08F;
    for (float v = r.z0 + first + (size.width * 0.5F); v + (size.width * 0.5F) + 0.1F < r.z1; v += pitch) {
        unit.Place(ornament, r.x0 + off, v, Face::East);
        // Room to pass between the two sides.
        if (r.Width() > (2.0F * (size.depth + 0.08F)) + 1.2F) {
            unit.Place(ornament, r.x1 - off, v, Face::West);
        }
    }
}

// Pieces side by side along the back wall, from the left as far as `end`.
void AlongBack(Unit& unit, Ornament ornament, float pitch, float end) {
    const LabRect& r = unit.Room();
    const ModelSize size = ModelSizeOf(ornament);
    for (float u = r.x0 + 0.1F + (size.width * 0.5F); u + (size.width * 0.5F) < end; u += pitch) {
        unit.Place(ornament, u, r.z1 - 0.08F - (size.depth * 0.5F), Face::Door);
    }
}

// A dormitory's shop, too shallow for rows behind the counter.
bool Shallow(const LabRect& r) { return r.Depth() < 7.5F; }

// The counter of a business that serves at its front, off the way in.
void FrontDesk(Unit& unit) {
    const LabRect& r = unit.Room();
    unit.Place(Ornament::ShopCounter, r.x1 - 1.1F, r.z0 + 1.9F, Face::Door) ||
        unit.Place(Ornament::ShopCounter, r.x0 + 1.1F, r.z0 + 1.9F, Face::Door);
}

// Machines or posts along the walls and back to back in rows on the floor,
// `row` of them in each, a way between every two rows.
void RowsOf(Unit& unit, Ornament ornament, float pitch, int row) {
    FrontDesk(unit);
    const LabRect& r = unit.Room();
    if (Shallow(r)) {
        AlongBack(unit, ornament, pitch, r.x1);
        AlongSides(unit, ornament, 1.3F, pitch);
        return;
    }
    const ModelSize size = ModelSizeOf(ornament);
    AlongSides(unit, ornament, 3.6F, pitch);
    const float side = size.depth + 1.3F;
    const float long_ = static_cast<float>(row) * pitch;
    Rows(r.x0 + side, r.x1 - side, r.z0 + 3.6F, r.z1 - 1.3F, long_ + 1.2F, (2.0F * size.depth) + 1.8F, [&](float u, float v) {
        for (int i = 0; i < row; ++i) {
            const float at = u - (long_ * 0.5F) + ((static_cast<float>(i) + 0.5F) * pitch);
            unit.Place(ornament, at, v - (size.depth * 0.5F) - 0.02F, Face::Door);
            unit.Place(ornament, at, v + (size.depth * 0.5F) + 0.02F, Face::Window);
        }
    });
    unit.Place(Ornament::Plant, r.x0 + 0.45F, r.z0 + 0.45F, Face::Window);
}

// Benches to wait on by the counter, workbenches in rows behind, every third
// place a machine.
void RepairShop(Unit& unit) {
    const LabRect& r = unit.Room();
    FrontDesk(unit);
    if (Shallow(r)) {
        AlongBack(unit, Ornament::Workbench, 2.1F, r.x1);
        return;
    }
    unit.Place(Ornament::Bench, r.x0 + 0.35F, r.z0 + 2.2F, Face::East);
    int at = 0;
    Rows(r.x0 + 0.3F, r.x1 - 0.3F, r.z0 + 3.2F, r.z1 - 0.1F, 2.6F, 2.8F, [&](float u, float v) {
        unit.Place(at++ % 3 == 2 ? Ornament::Machine : Ornament::Workbench, u, v, Face::Door);
    });
    unit.Place(Ornament::Plant, r.x0 + 0.45F, r.z0 + 0.45F, Face::Window);
}

// A desk and benches at the front, shelves for the clinic's parts and a basin
// along the back wall, beds down the sides between.
void Clinic(Unit& unit) {
    const LabRect& r = unit.Room();
    FrontDesk(unit);
    if (Shallow(r)) {
        // The parts' shelf stands behind the counter.
        unit.Place(Ornament::ShopShelf, r.x1 - 1.1F, r.z1 - 0.32F, Face::Door);
        AlongBack(unit, Ornament::HospitalBed, 1.3F, r.x1 - 2.1F);
        return;
    }
    unit.Place(Ornament::Bench, r.x0 + 0.35F, r.z0 + 2.2F, Face::East);
    unit.Place(Ornament::Washbasin, r.x1 - 0.5F, r.z1 - 0.32F, Face::Door);
    int shelves = 0;
    for (float u = r.x0 + 1.0F; u + 1.9F < r.x1 && shelves < 3; u += 1.9F) {
        shelves += unit.Place(Ornament::ShopShelf, u, r.z1 - 0.32F, Face::Door) ? 1 : 0;
    }
    unit.Keep(r.x0, r.x1, r.z1 - 1.5F, r.z1);
    AlongSides(unit, Ornament::HospitalBed, 3.6F, 2.3F);
    unit.Place(Ornament::Plant, r.x0 + 0.45F, r.z0 + 0.45F, Face::Window);
}

}  // namespace

bool FurnishTrade(Unit& unit, const LabUnit& lab) {
    switch (lab.kind) {
        case LabSpace::Boutique: Boutique(unit); return true;
        case LabSpace::Cafe: Cafe(unit, false); return true;
        case LabSpace::Bar: Cafe(unit, true); return true;
        case LabSpace::Kiosk: Kiosk(unit); return true;
        case LabSpace::FoodCourt: FoodCourt(unit); return true;
        case LabSpace::Concourse: Concourse(unit); return true;
        // REQ-338
        case LabSpace::Arcade: RowsOf(unit, Ornament::ArcadeCabinet, 0.85F, 4); return true;
        case LabSpace::ChargingBay: RowsOf(unit, Ornament::Charger, 1.2F, 3); return true;
        case LabSpace::RepairShop: RepairShop(unit); return true;
        case LabSpace::Clinic: Clinic(unit); return true;
        default: return false;
    }
}

}  // namespace mechapunk::furnish
