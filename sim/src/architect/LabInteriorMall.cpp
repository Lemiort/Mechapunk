// A shopping centre's floors (LabMall.hpp). Every floor has a street 6 m
// wide across the box behind the shops on the front, 12 m deep, that face
// it with open fronts and look out on the street outside; on the ground
// floor the glass atrium joins the street to the doors, above it is a void
// the galleries look down into. Behind the street, in the middle, the core
// and restrooms open on it, back of house behind them; to either side the
// back half is cut into slots: at the west end the anchor (a supermarket
// on the ground floor, a department store above, on the top floor a
// cinema's foyer with its screens behind), at the east end of the top floor
// a food court (kiosks along the back, tables before them), and between
// shops about 10 m wide, 14 m deep with their stock rooms behind and the
// centre's back of house, a strip to deliver along, behind those. The shops,
// the food court and the screens take what depth a mall has (REQ-338); behind
// the core are the centre's storeroom and its plant room. A shop's
// trade comes from the lot's seed: boutiques, cafes, corner shops, and on
// the top floor bars.

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

#include "mechapunk/sim/architect/KitFloorplate.hpp"
#include "mechapunk/sim/architect/LabMall.hpp"
#include "mechapunk/sim/architect/LabPlan.hpp"
#include "mechapunk/sim/architect/LabWorkGrid.hpp"

namespace mechapunk {
namespace {

using kit::Rect;

constexpr int kFront = 12;   // The front shops' depth.
constexpr int kStreet = 6;   // The street's width.
constexpr int kShop = 14;    // A back shop's depth before its stock room, at least.
constexpr int kShopWide = 10;
constexpr int kStockDeep = 8;  // A shop's stock room's depth at most.
constexpr int kFrontWide = 8;
constexpr int kRestroom = 4;
constexpr int kScreen = 12;  // A cinema screen's width ...
constexpr int kScreenDeep = 22;  // ... and depth at least.
constexpr int kFoyer = 6;
constexpr int kKiosk = 6;
constexpr int kKioskDeep = 5;
constexpr int kTables = 12;  // The food court's depth before the kiosks at least.
constexpr int kCourtStore = 8;  // The store behind the kiosks, at most.
constexpr int kKioskDeepest = 12;
constexpr int kService = 4;  // The strip along the back wall, at most.
constexpr int kCoreStore = 12;  // The store behind the core, the plant room behind it.
constexpr int kPlantLeast = 8;

}  // namespace

MallFloors::MallFloors(const KitParams& p, const std::vector<Mass>& masses) : p_(p), masses_(masses) {
    bounds_ = {p.lotWidth, 0, p.lotDepth, 0};
    for (const Mass& mass : masses) {
        if (mass.kind == MassKind::Block && mass.firstFloor == 0) {
            bounds_ = {std::min(bounds_.x0, mass.x0), std::max(bounds_.x1, mass.x1), std::min(bounds_.z0, mass.z0), std::max(bounds_.z1, mass.z1)};
            top_ = std::max(top_, mass.endFloor - 1U);
        }
    }
    const kit::Floorplate ground(masses, p.lotWidth, p.lotDepth, 0);
    atrium_.assign(static_cast<std::size_t>(p.lotWidth * p.lotDepth), 0);
    for (int z = 0; z < p.lotDepth; ++z) {
        for (int x = 0; x < p.lotWidth; ++x) {
            const int index = ground.At(x, z);
            atrium_[static_cast<std::size_t>((z * p.lotWidth) + x)] = index >= 0 && masses[static_cast<std::size_t>(index)].kind == MassKind::Glass ? 1 : 0;
        }
    }
    street1_ = std::max(bounds_.z0 + kStreet, bounds_.z1 - kFront);
    street0_ = street1_ - kStreet;
}

bool MallFloors::Atrium(int x, int z) const {
    return x >= 0 && z >= 0 && x < p_.lotWidth && z < p_.lotDepth && atrium_[static_cast<std::size_t>((z * p_.lotWidth) + x)] != 0;
}

Rect MallFloors::Core(const std::vector<char>& shared, int width, int coreDepth) const {
    const int x0 = ((bounds_.x0 + bounds_.x1) / 2) - (width / 2);
    const Rect core{x0, x0 + width, street0_ - coreDepth, street0_};
    for (int z = core.z0; z < core.z1; ++z) {
        for (int x = core.x0; x < core.x1; ++x) {
            if (x < 0 || z < 0 || x >= p_.lotWidth || z >= p_.lotDepth || shared[static_cast<std::size_t>((z * p_.lotWidth) + x)] == 0) {
                return {0, 0, 0, 0};
            }
        }
    }
    return core;
}

void MallFloors::Floor(std::uint32_t floor, const Rect& core, LabFloorPlan& plan) const {
    const kit::Floorplate plate(masses_, p_.lotWidth, p_.lotDepth, floor);
    const auto room = [&](int x, int z) {
        const int index = plate.At(x, z);
        if (index < 0) {
            return false;
        }
        const Mass& mass = masses_[static_cast<std::size_t>(index)];
        return mass.kind == MassKind::Block || (mass.kind == MassKind::Glass && floor == mass.firstFloor);
    };
    const float wall = p_.wallThickness;
    // A unit on these tiles; doorOnPlusZ: it opens toward +z.
    const auto add = [&](const Rect& tiles, LabSpace kind, LabEnclosure enclosure, bool doorOnPlusZ) {
        if (tiles.x1 <= tiles.x0 || tiles.z1 <= tiles.z0) {
            return;
        }
        LabUnit unit;
        unit.kind = kind;
        unit.enclosure = enclosure;
        unit.facade = workgrid::FacadeOf(tiles, room);
        unit.rect = workgrid::Inset(tiles, unit.facade, wall);
        unit.doorOnPlusZ = enclosure == LabEnclosure::Open ? false : doorOnPlusZ;
        unit.windowsOnPlusZ = true;
        unit.doorX = enclosure == LabEnclosure::Open ? unit.rect.x0 : unit.rect.x0 + 0.8F;
        if (kind != LabSpace::Restroom || !LayOutHome(kind, unit.rect.Width(), unit.rect.Depth(), unit)) {
            unit.rooms = {{LabRoomKind::Whole, {0.0F, unit.rect.Width(), 0.0F, unit.rect.Depth()}}};
        }
        if (unit.rect.Width() > 1.0F && unit.rect.Depth() > 1.0F) {
            plan.units.push_back(unit);
        }
    };
    const auto all = [&](const Rect& r) {
        for (int z = r.z0; z < r.z1; ++z) {
            for (int x = r.x0; x < r.x1; ++x) {
                if (!room(x, z)) {
                    return false;
                }
            }
        }
        return r.x1 > r.x0 && r.z1 > r.z0;
    };
    // The trades of the shops, the same for the same lot.
    std::uint32_t seed = (p_.seed * 2654435761U) ^ (floor * 40503U);
    const auto trade = [&] {
        constexpr std::array kGround{LabSpace::Boutique, LabSpace::Cafe, LabSpace::Shop, LabSpace::Boutique};
        constexpr std::array kTop{LabSpace::Cafe, LabSpace::Bar, LabSpace::Cafe, LabSpace::Boutique};
        seed = (seed * 1103515245U) + 12345U;
        const std::size_t pick = (seed >> 16U) % kGround.size();
        return floor == top_ && floor > 0 ? kTop.at(pick) : kGround.at(pick);
    };
    const auto shops = [&](int x0, int x1, int z0, int z1, int wide, bool doorOnPlusZ) {
        const int count = std::max(1, static_cast<int>(std::lround(static_cast<float>(x1 - x0) / static_cast<float>(wide))));
        for (int i = 0; i < count; ++i) {
            const int a = x0 + (((x1 - x0) * i) / count);
            const int b = x0 + (((x1 - x0) * (i + 1)) / count);
            add({a, b, z0, z1}, trade(), LabEnclosure::Boxed, doorOnPlusZ);
        }
    };
    const int s0 = street0_;
    const int s1 = street1_;
    // The street and the atrium.
    for (const Rect& r : kit::RectsWhere(p_.lotWidth, p_.lotDepth, [&](int x, int z) { return room(x, z) && z >= s0 && z < s1; })) {
        add(r, LabSpace::Concourse, LabEnclosure::Open, false);
    }
    for (const Rect& r : kit::RectsWhere(p_.lotWidth, p_.lotDepth, [&](int x, int z) { return room(x, z) && z >= s1 && Atrium(x, z); })) {
        add(r, LabSpace::Concourse, LabEnclosure::Open, false);
    }
    // The front shops, cut at the atrium.
    for (const Rect& r : kit::RectsWhere(p_.lotWidth, p_.lotDepth, [&](int x, int z) { return room(x, z) && z >= s1 && !Atrium(x, z); })) {
        shops(r.x0, r.x1, r.z0, r.z1, kFrontWide, false);
    }
    // The core with restrooms either side, back of house behind.
    Rect plant{0, 0, bounds_.z0, bounds_.z0};
    int bar0 = bounds_.x0 + ((bounds_.x1 - bounds_.x0) / 2);
    int bar1 = bar0;
    if (core.x1 > core.x0) {
        bar0 = core.x0;
        bar1 = core.x1;
        const Rect west{core.x0 - kRestroom, core.x0, core.z0, core.z1};
        const Rect east{core.x1, core.x1 + kRestroom, core.z0, core.z1};
        if (all(west)) {
            add(west, LabSpace::Restroom, LabEnclosure::Boxed, true);
            plan.units.back().doorX = plan.units.back().rect.x1 - 0.8F;
            bar0 = west.x0;
        }
        if (all(east)) {
            add(east, LabSpace::Restroom, LabEnclosure::Boxed, true);
            bar1 = east.x1;
        }
        plant.z1 = core.z0 - kCoreStore;
        if (plant.z1 - plant.z0 < kPlantLeast) {
            plant.z1 = plant.z0;
        }
        plant.x0 = bar0;
        plant.x1 = bar1;
        add({bar0, bar1, plant.z1, core.z0}, LabSpace::Stock, LabEnclosure::Open, true);
    }
    // The back half either side of the bar.
    const int back0 = bounds_.z0;
    const int width = bounds_.x1 - bounds_.x0;
    for (const bool westSide : {true, false}) {
        int x0 = westSide ? bounds_.x0 : bar1;
        int x1 = westSide ? bar0 : bounds_.x1;
        if (x1 - x0 < kShopWide / 2) {
            continue;
        }
        const bool top = floor == top_ && floor > 0;
        if (westSide) {
            // The anchor at the west end.
            const int anchor = std::min(x1 - x0, std::clamp(width / (top ? 3 : 4), 20, top ? 36 : 30));
            const Rect slot{x0, x0 + anchor, back0, s0};
            if (top) {
                add({slot.x0, slot.x1, s0 - kFoyer, s0}, LabSpace::Foyer, LabEnclosure::Open, true);
                const int screens0 = std::min(std::max(back0, s0 - kFoyer - kScreenDeep), back0 + kService);
                const int count = std::max(1, anchor / kScreen);
                for (int i = 0; i < count; ++i) {
                    add({slot.x0 + ((anchor * i) / count), slot.x0 + ((anchor * (i + 1)) / count), screens0, s0 - kFoyer}, LabSpace::Cinema,
                        LabEnclosure::Boxed, true);
                }
                add({slot.x0, slot.x1, back0, screens0}, LabSpace::Stock, LabEnclosure::Open, true);
            } else {
                add(slot, floor == 0 ? LabSpace::Market : LabSpace::Boutique, LabEnclosure::Boxed, true);
            }
            x0 += anchor;
        } else if (top) {
            // The food court at the east end.
            const int court = std::min(x1 - x0, std::clamp(width / 4, 18, 26));
            const int kiosks0 = std::min(std::max(back0, s0 - kTables - kKioskDeep), back0 + kCourtStore);
            const int kiosks = std::clamp((s0 - kiosks0) / 3, kKioskDeep, kKioskDeepest);
            const int tables = std::min(std::max(kTables, s0 - kiosks0 - kiosks), s0 - back0);
            add({x1 - court, x1, s0 - tables, s0}, LabSpace::FoodCourt, LabEnclosure::Open, true);
            const int count = std::max(1, court / kKiosk);
            for (int i = 0; i < count && s0 - tables > kiosks0; ++i) {
                add({x1 - court + ((court * i) / count), x1 - court + ((court * (i + 1)) / count), kiosks0, s0 - tables}, LabSpace::Kiosk,
                    LabEnclosure::Boxed, true);
            }
            add({x1 - court, x1, back0, kiosks0}, LabSpace::Stock, LabEnclosure::Open, true);
            x1 -= court;
        }
        if (x1 - x0 < kShopWide / 2) {
            continue;
        }
        // Shops between, their stock rooms behind, back of house behind those.
        // Whether each is there goes by the least depths, as it always has:
        // saves name a store by its unit's place in the plan.
        const int least = std::max(back0, s0 - kShop);
        const int stock0 = std::min(std::max(back0, least - kStockDeep), back0 + kService);
        const int front0 = std::min(least, stock0 + kStockDeep);
        add({x0, x1, back0, stock0}, LabSpace::Stock, LabEnclosure::Open, true);
        const int count = std::max(1, static_cast<int>(std::lround(static_cast<float>(x1 - x0) / static_cast<float>(kShopWide))));
        for (int i = 0; i < count; ++i) {
            const int a = x0 + (((x1 - x0) * i) / count);
            const int b = x0 + (((x1 - x0) * (i + 1)) / count);
            const bool stock = front0 - back0 >= 3;
            const std::size_t shop = plan.units.size();
            add({a, b, stock ? front0 : back0, s0}, trade(), LabEnclosure::Boxed, true);
            if (stock) {
                add({a, b, stock0, front0}, LabSpace::Stock, LabEnclosure::Boxed, true);
                // REQ-356
                if (plan.units.size() == shop + 2) {
                    plan.units.back().storeOf = static_cast<std::uint32_t>(shop);
                    plan.units[shop].backDoorX = plan.units.back().doorX;
                }
            }
        }
    }
    // Last, so that the units before it keep their places.
    add(plant, LabSpace::Plant, LabEnclosure::Open, true);
}

}  // namespace mechapunk
