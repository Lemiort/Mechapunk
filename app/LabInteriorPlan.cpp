// Where the rooms of a lab home go (LabInterior.hpp): the core, the
// corridor, and the homes, shops and lobby cut along the facade's bays.

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

#include "BuildingKitInternal.hpp"
#include "LabInterior.hpp"

namespace mechapunk {
namespace {

using kit::Floorplate;
using kit::Hash;

constexpr float kCorridorHalf = 0.8F;

// The tiles a floor stands on, as one rectangle (the home styles' floors
// are rectangles); none when the floor is empty.
bool FloorRect(const std::vector<Mass>& masses, const KitParams& p, std::uint32_t floor, LabRect& rect) {
    const Floorplate plate(masses, p.lotWidth, p.lotDepth, floor);
    bool any = false;
    for (int z = 0; z < p.lotDepth; ++z) {
        for (int x = 0; x < p.lotWidth; ++x) {
            if (plate.At(x, z) < 0) {
                continue;
            }
            const auto fx = static_cast<float>(x);
            const auto fz = static_cast<float>(z);
            if (!any) {
                rect = {fx, fx + 1.0F, fz, fz + 1.0F};
                any = true;
            }
            rect.x0 = std::min(rect.x0, fx);
            rect.x1 = std::max(rect.x1, fx + 1.0F);
            rect.z0 = std::min(rect.z0, fz);
            rect.z1 = std::max(rect.z1, fz + 1.0F);
        }
    }
    return any;
}

// How many bays each unit of a run of `count` bays takes: `corner` at an
// end on the building's corner, `typical` between, the bays left over
// spread one each from the middle out.
std::vector<int> Split(int count, bool cornerFirst, bool cornerLast, int typical, int corner) {
    if (count <= 0) {
        return {};
    }
    const int first = cornerFirst ? corner : 0;
    const int last = cornerLast ? corner : 0;
    if (first + last + std::min(typical, 1) > count) {
        if (cornerFirst && cornerLast && count >= 2 * typical) {
            return {count / 2, count - (count / 2)};
        }
        return {count};
    }
    const int middle = count - first - last;
    const int units = middle / typical;
    int left = middle % typical;
    std::vector<int> sizes;
    if (first > 0) {
        sizes.push_back(first);
    }
    const auto start = static_cast<int>(sizes.size());
    for (int unit = 0; unit < units; ++unit) {
        sizes.push_back(typical);
    }
    if (last > 0) {
        sizes.push_back(last);
    }
    if (units == 0 && sizes.empty()) {
        return {count};
    }
    if (units == 0) {
        // Too few between the corners: the corners take them.
        sizes.front() += left;
        return sizes;
    }
    for (int step = 0; left > 0; ++step, --left) {
        const int index = start + (units / 2) + (((step % 2) == 0 ? 1 : -1) * ((step + 1) / 2));
        sizes.at(static_cast<std::size_t>(std::clamp(index, start, start + units - 1))) += 1;
    }
    return sizes;
}

}  // namespace

const char* LabSpaceName(LabSpace space) {
    switch (space) {
        case LabSpace::Lobby: return "lobby";
        case LabSpace::Shop: return "shop";
        case LabSpace::DormRoom: return "dorm room";
        case LabSpace::Studio: return "studio";
        case LabSpace::Flat: return "flat";
    }
    return "?";
}

bool HasInterior(LabStyle style) {
    using enum LabStyle;
    return style == Dorm || style == Slab || style == Setback || style == Terraced || style == Gallery;
}

LabInterior PlanInterior(const KitParams& p) {
    LabInterior interior;
    if (!HasInterior(p.style)) {
        return interior;
    }
    const std::vector<Mass> masses = MassingOf(p);
    std::uint32_t top = 0;
    for (const Mass& mass : masses) {
        top = std::max(top, mass.endFloor);
    }
    std::vector<LabRect> rects;
    LabRect shared{0.0F, static_cast<float>(p.lotWidth), 0.0F, static_cast<float>(p.lotDepth)};
    for (std::uint32_t floor = 0; floor < top; ++floor) {
        LabRect rect;
        // Floors that step in at the top (ziggurat steps set in the lab) have
        // no rooms.
        if (!FloorRect(masses, p, floor, rect) ||
            (!rects.empty() && (rect.x0 != rects.front().x0 || rect.x1 != rects.front().x1))) {
            break;
        }
        rects.push_back(rect);
        shared = {std::max(shared.x0, rect.x0), std::min(shared.x1, rect.x1), std::max(shared.z0, rect.z0),
                  std::min(shared.z1, rect.z1)};
    }
    if (rects.empty() || shared.Width() < 6.0F || shared.Depth() < 6.0F) {
        return interior;
    }
    const float wall = p.wallThickness;
    const bool deck = p.style == LabStyle::Gallery;
    const bool dorm = p.style == LabStyle::Dorm;
    const bool shops = RulesOf(p.style).shopfront;
    interior.lifts = rects.size() > 6U && !dorm ? 2U : 1U;
    // The corridor runs through the middle of the part every floor shares.
    const float corridorZ = (shared.z0 + shared.z1) * 0.5F;
    const int typical = dorm ? 1 : 2 + static_cast<int>(Hash(p.seed, 1201U) % 2U);
    const int corner = dorm ? 1 : 3;
    for (std::uint32_t floor = 0; floor < rects.size(); ++floor) {
        const LabRect& outer = rects[floor];
        LabFloorPlan plan;
        plan.floor = floor;
        plan.inside = {outer.x0 + wall, outer.x1 - wall, outer.z0 + wall, outer.z1 - wall};
        // The facade's bays along the long faces (BuildingKitInternal's Bays).
        const float width = outer.Width();
        const int bays = std::max(1, static_cast<int>(std::lround(width / std::max(p.bayWidth, 1.0F))));
        for (int line = 0; line <= bays; ++line) {
            plan.bayLines.push_back(outer.x0 + (width * static_cast<float>(line) / static_cast<float>(bays)));
        }
        const auto at = [&](int line) {
            if (line == 0) {
                return plan.inside.x0;
            }
            if (line == bays) {
                return plan.inside.x1;
            }
            return plan.bayLines.at(static_cast<std::size_t>(line));
        };
        // The core: two bays (three with two lifts) in the middle.
        const int coreBays = std::min(bays, interior.lifts == 2U ? 3 : 2);
        const int core0 = std::max(0, (bays - coreBays) / 2);
        const int core1 = core0 + coreBays;
        plan.corridor = !deck;
        plan.corridorZ0 = corridorZ - kCorridorHalf;
        plan.corridorZ1 = corridorZ + kCorridorHalf;
        plan.core = {at(core0), at(core1), plan.inside.z0, deck ? plan.inside.z1 : plan.corridorZ0};
        const auto cut = [&](int from, int to, float z0, float z1, bool plusZDoor, bool windowsPlusZ, bool street) {
            const std::vector<int> sizes =
                street ? Split(to - from, from == 0, to == bays, 2, 2) : Split(to - from, from == 0, to == bays, typical, corner);
            int line = from;
            for (const int size : sizes) {
                LabUnit unit;
                unit.rect = {at(line), at(line + size), z0, z1};
                unit.bays = static_cast<std::uint32_t>(size);
                unit.kind = street ? LabSpace::Shop : dorm ? LabSpace::DormRoom : size <= 2 ? LabSpace::Studio : LabSpace::Flat;
                unit.doorOnPlusZ = plusZDoor;
                unit.windowsOnPlusZ = windowsPlusZ;
                // Shops open in the middle; homes at the end nearer the core.
                const float middle = (unit.rect.x0 + unit.rect.x1) * 0.5F;
                const float coreMiddle = (plan.core.x0 + plan.core.x1) * 0.5F;
                unit.doorX = street ? middle : middle < coreMiddle ? unit.rect.x1 - 0.8F : unit.rect.x0 + 0.8F;
                plan.units.push_back(unit);
                line += size;
            }
        };
        if (deck) {
            // Homes the whole depth, their doors on the walkway.
            cut(0, core0, plan.inside.z0, plan.inside.z1, true, false, false);
            cut(core1, bays, plan.inside.z0, plan.inside.z1, true, false, false);
        } else {
            cut(0, core0, plan.inside.z0, plan.corridorZ0, true, false, false);
            cut(core1, bays, plan.inside.z0, plan.corridorZ0, true, false, false);
            if (floor == 0 && shops) {
                cut(0, core0, plan.corridorZ1, plan.inside.z1, true, true, true);
                cut(core1, bays, plan.corridorZ1, plan.inside.z1, true, true, true);
                LabUnit lobby;
                lobby.kind = LabSpace::Lobby;
                lobby.rect = {plan.core.x0, plan.core.x1, plan.corridorZ1, plan.inside.z1};
                lobby.bays = static_cast<std::uint32_t>(coreBays);
                lobby.doorX = (plan.core.x0 + plan.core.x1) * 0.5F;
                lobby.doorOnPlusZ = true;
                lobby.windowsOnPlusZ = true;
                plan.units.push_back(lobby);
            } else {
                cut(0, bays, plan.corridorZ1, plan.inside.z1, false, true, false);
            }
        }
        interior.floors.push_back(plan);
    }
    return interior;
}

}  // namespace mechapunk
