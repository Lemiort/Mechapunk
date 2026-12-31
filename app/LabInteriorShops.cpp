// The furniture of shops of every trade and of a mall's common parts
// (LabInterior.hpp), laid out with the placer of LabFurnish.hpp in the
// unit's frame: u across its front, v from the front (where it opens) to
// its back wall. A boutique's shelves; a cafe's counter before
// its back bar and small tables; a bar's stools along it; a food kiosk's
// counter with the kitchen behind; the food court's tables; benches and
// plants down a mall's street.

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
    for (float u = r.x0 + 1.05F; u + 0.9F < r.x1; u += 1.9F) {
        unit.Place(Ornament::ShopShelf, u, r.z1 - 0.32F, Face::Door);
    }
    unit.Place(Ornament::ShopCounter, r.x1 - 1.4F, r.z1 - 2.0F, Face::Door) ||
        unit.Place(Ornament::ShopCounter, (r.x0 + r.x1) * 0.5F, r.z1 - 2.0F, Face::Door);
    Rows(r.x0 + 0.6F, r.x1 - 0.6F, r.z0 + 1.6F, r.z1 - 2.6F, 3.0F, 2.4F, [&](float u, float v) {
        unit.Place(Ornament::ShopShelf, u, v - 0.26F, Face::Door);
        unit.Place(Ornament::ShopShelf, u, v + 0.26F, Face::Window);
    });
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

}  // namespace

bool FurnishTrade(Unit& unit, const LabUnit& lab) {
    switch (lab.kind) {
        case LabSpace::Boutique: Boutique(unit); return true;
        case LabSpace::Cafe: Cafe(unit, false); return true;
        case LabSpace::Bar: Cafe(unit, true); return true;
        case LabSpace::Kiosk: Kiosk(unit); return true;
        case LabSpace::FoodCourt: FoodCourt(unit); return true;
        case LabSpace::Concourse: Concourse(unit); return true;
        default: return false;
    }
}

}  // namespace mechapunk::furnish
