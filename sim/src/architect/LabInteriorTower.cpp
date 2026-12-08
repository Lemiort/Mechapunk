// The floors of a tower of homes (LabTowerHomes.hpp). The architect tries
// corridors at every depth before and behind the core and keeps the layout
// whose homes reach the windows without running deep (a home deeper than
// kDeep loses more than it gains), with the fewest store rooms and the
// least corridor: one corridor the core opens on (before it, or behind it,
// through a spur from its face where it stands off it), and maybe a second
// on its other side joined by a link beside the core. Homes are cut on runs
// of the same depth from a corridor out to the windows by the homes'
// architect; a run at a corridor's end takes in the floor beyond it; a wing
// deeper than kDeep with windows down both sides gets a corridor down its
// middle and turned homes either side; a run with no window at its far end,
// or too shallow for a studio, becomes tenants' store rooms; tiles no
// corridor reaches, shut risers. Floors of the same shape share the choice;
// the core goes where the tower's floors lay out best.

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <map>
#include <vector>

#include "mechapunk/sim/architect/KitFloorplate.hpp"
#include "mechapunk/sim/architect/LabPlan.hpp"
#include "mechapunk/sim/architect/LabTowerHomes.hpp"
#include "mechapunk/sim/architect/LabWorkGrid.hpp"

namespace mechapunk {

using kit::Rect;
using kit::RectsWhere;

TowerHomes::TowerHomes(const KitParams& p, int coreDepth) : p_(p), coreDepth_(coreDepth) {
    for (std::size_t type = 0; type < remaining_.size(); ++type) {
        remaining_.at(type) = p.demand.at(type);
    }
    for (float depth = 3.0F; depth < 12.0F; depth += 0.5F) {
        LabUnit probe;
        if (LayOutHome(LabSpace::Studio, 8.0F, depth, probe)) {
            shallowest_ = depth;
            break;
        }
    }
}

bool TowerHomes::Room(const std::vector<char>& mask, int x, int z) const {
    return x >= 0 && z >= 0 && x < p_.lotWidth && z < p_.lotDepth && mask[Cell(x, z)] != 0;
}

void TowerHomes::Floor(const Rect& core, const std::vector<char>& mask, LabFloorPlan& plan, bool top) {
    Corridors best;
    if (const auto found = chosen_.find(mask); found != chosen_.end()) {
        best = found->second;
    } else {
        (void)Search(core, mask, best);
        chosen_[mask] = best;
    }
    float score = 0.0F;
    Layout(core, mask, best, &plan, top, score);
}

// The best corridors for a floor round this core, and their score
// (lowest where none fit).
float TowerHomes::Search(const Rect& core, const std::vector<char>& mask, Corridors& best) {
    constexpr int kReach = 12;
    float bestScore = -1e9F;
    const auto consider = [&](const Corridors& choice) {
        float score = 0.0F;
        if (Layout(core, mask, choice, nullptr, false, score) && score > bestScore) {
            bestScore = score;
            best = choice;
        }
    };
    for (int front = -1; front <= std::min(p_.lotDepth - 2, core.z1 + kReach); front = front < 0 ? core.z1 : front + 1) {
        for (int back = -1; back <= core.z0 - 2; back = back < 0 ? std::max(0, core.z0 - 2 - kReach) : back + 1) {
            if (front < 0 && back < 0) {
                continue;
            }
            if (front >= 0 && back >= 0) {
                consider({front, back, -1});
                consider({front, back, 1});
            } else {
                consider({front, back, 0});
            }
        }
    }
    return bestScore;
}

Rect TowerHomes::Core(const std::vector<char>& shared, const std::map<std::vector<char>, int>& shapes, Rect core) {
    Rect bounds{p_.lotWidth, 0, p_.lotDepth, 0};
    for (int z = 0; z < p_.lotDepth; ++z) {
        for (int x = 0; x < p_.lotWidth; ++x) {
            if (shared[Cell(x, z)] != 0) {
                bounds = {std::min(bounds.x0, x), std::max(bounds.x1, x + 1), std::min(bounds.z0, z), std::max(bounds.z1, z + 1)};
            }
        }
    }
    const int width = core.x1 - core.x0;
    std::vector<Rect> candidates{core};
    for (const int x0 : {bounds.x0, ((bounds.x0 + bounds.x1) / 2) - (width / 2), bounds.x1 - width}) {
        for (const int z0 : {bounds.z0, ((bounds.z0 + bounds.z1) / 2) - (coreDepth_ / 2), bounds.z1 - coreDepth_}) {
            if (CoreFits(shared, x0, z0, width)) {
                candidates.push_back({x0, x0 + width, z0, z0 + coreDepth_});
            }
        }
    }
    float bestScore = -1e30F;
    Rect best = core;
    for (const Rect& candidate : candidates) {
        float score = 0.0F;
        for (const auto& [mask, count] : shapes) {
            Corridors corridors;
            score += Search(candidate, mask, corridors) * static_cast<float>(count);
        }
        if (score > bestScore + 1e-3F) {
            bestScore = score;
            best = candidate;
        }
    }
    return best;
}

bool TowerHomes::CoreFits(const std::vector<char>& shared, int x0, int z0, int width) const {
    for (int z = z0; z < z0 + coreDepth_; ++z) {
        for (int x = x0; x < x0 + width; ++x) {
            if (x < 0 || z < 0 || x >= p_.lotWidth || z >= p_.lotDepth || shared[Cell(x, z)] == 0) {
                return false;
            }
        }
    }
    return true;
}

// Lays out a floor of homes on the corridors given; with no plan, only
// scores it. False where the corridors don't fit the floor.
bool TowerHomes::Layout(const Rect& core, const std::vector<char>& mask, const Corridors& choice, LabFloorPlan* plan, bool top,
                        float& score) {
    const auto room = [&](int x, int z) { return Room(mask, x, z); };
    constexpr int kCorridor = 2;
    constexpr int kDeep = 12;
    constexpr float kAisle = 0.5F;
    if (choice.front < 0 && choice.back < 0) {
        return false;
    }
    std::vector<char> used(static_cast<std::size_t>(p_.lotWidth * p_.lotDepth), 0);
    const auto free = [&](int x, int z) {
        return x >= 0 && z >= 0 && x < p_.lotWidth && z < p_.lotDepth && room(x, z) && used[Cell(x, z)] == 0;
    };
    const auto take = [&](const Rect& r) {
        for (int z = r.z0; z < r.z1; ++z) {
            for (int x = r.x0; x < r.x1; ++x) {
                used[Cell(x, z)] = 1;
            }
        }
        score -= kAisle * static_cast<float>((r.x1 - r.x0) * (r.z1 - r.z0));
    };
    const auto clear = [&](const Rect& r) {
        for (int z = r.z0; z < r.z1; ++z) {
            for (int x = r.x0; x < r.x1; ++x) {
                if (!free(x, z)) {
                    return false;
                }
            }
        }
        return true;
    };
    // A corridor at z: through [a0, a1), as far as the floor lets it run.
    const auto run = [&](int z, int a0, int a1) {
        const auto open = [&](int x) { return free(x, z) && free(x, z + 1); };
        Rect corridor{a0, a1, z, z + kCorridor};
        for (int x = a0; x < a1; ++x) {
            if (!open(x)) {
                return Rect{};
            }
        }
        while (open(corridor.x0 - 1)) {
            --corridor.x0;
        }
        while (open(corridor.x1)) {
            ++corridor.x1;
        }
        return corridor;
    };
    used.assign(used.size(), 0);
    for (int z = core.z0; z < core.z1; ++z) {
        for (int x = core.x0; x < core.x1; ++x) {
            used[Cell(x, z)] = 1;
        }
    }
    // The corridor the core opens on, and the spur to it.
    const bool facesBack = choice.front < 0;
    const int z1 = facesBack ? choice.back : choice.front;
    const int middle = (core.x0 + core.x1) / 2;
    const Rect spur = facesBack ? Rect{middle - 1, middle + 1, z1 + kCorridor, core.z0} : Rect{middle - 1, middle + 1, core.z1, z1};
    const int gap = spur.z1 - spur.z0;
    if (gap == 1 || (gap > 0 && !clear(spur))) {
        return false;
    }
    std::vector<Rect> links;
    if (gap > 0) {
        take(spur);
        links.push_back(spur);
    }
    const Rect first = run(z1, middle - 1, middle + 1);
    if (first.x1 <= first.x0) {
        return false;
    }
    take(first);
    std::vector<Rect> corridors{first};
    if (choice.front >= 0 && choice.back >= 0) {
        const int sx = choice.side < 0 ? core.x0 - kCorridor : core.x1;
        const Rect link{sx, sx + kCorridor, choice.back + kCorridor, choice.front};
        if (!clear(link)) {
            return false;
        }
        take(link);
        links.push_back(link);
        const Rect second = run(choice.back, sx, sx + kCorridor);
        if (second.x1 <= second.x0) {
            return false;
        }
        take(second);
        corridors.push_back(second);
    }
    // Homes from a corridor outward (dir -1: toward -z).
    const auto strips = [&](const Rect& corridor, int dir) {
        const int start = dir < 0 ? corridor.z0 - 1 : corridor.z1;
        const auto depth = [&](int x) {
            int n = 0;
            while (free(x, start + (dir * n))) {
                ++n;
            }
            return n;
        };
        for (int x = corridor.x0; x < corridor.x1;) {
            const int n = depth(x);
            int x1 = x + 1;
            while (x1 < corridor.x1 && depth(x1) == n) {
                ++x1;
            }
            if (n > 0) {
                Rect strip = dir < 0 ? Rect{x, x1, start + 1 - n, start + 1} : Rect{x, x1, start, start + n};
                // At the corridor's ends the run takes in the floor beyond.
                const auto column = [&](int cx) {
                    for (int z = strip.z0; z < strip.z1; ++z) {
                        if (!free(cx, z)) {
                            return false;
                        }
                    }
                    return true;
                };
                while (x == corridor.x0 && column(strip.x0 - 1)) {
                    --strip.x0;
                }
                while (x1 == corridor.x1 && column(strip.x1)) {
                    ++strip.x1;
                }
                for (int z = strip.z0; z < strip.z1; ++z) {
                    for (int sx = strip.x0; sx < strip.x1; ++sx) {
                        used[Cell(sx, z)] = 1;
                    }
                }
                const std::uint8_t facade = workgrid::FacadeOf(strip, room);
                // Homes need windows at the far end, away from the corridor.
                const std::uint8_t far = dir < 0 ? 4U : 8U;
                const bool windows = (facade & far) != 0;
                const float wide = static_cast<float>(strip.x1 - strip.x0);
                // A deep wing with windows down both its sides: a corridor
                // down its middle, turned homes either side.
                const int side = (strip.x1 - strip.x0 - kCorridor) / 2;
                // A wing's side is open where the outside is past it, or
                // past a sliver no corridor reaches (offset bodies).
                const auto open = [&](int cx, int step) {
                    const auto outside = [&](int ox, int z) { return ox < 0 || ox >= p_.lotWidth || !room(ox, z); };
                    int out = 0;
                    for (int z = strip.z0; z < strip.z1; ++z) {
                        out += outside(cx, z) || (free(cx, z) && outside(cx + step, z)) ? 1 : 0;
                    }
                    return out * 2 > strip.z1 - strip.z0;
                };
                if (n > kDeep && side <= kDeep + 1 && open(strip.x0 - 1, -1) && open(strip.x1, 1) &&
                    static_cast<float>(side) - p_.wallThickness >= shallowest_) {
                    const int cx = strip.x0 + side;
                    const Rect link{cx, cx + kCorridor, strip.z0, strip.z1};
                    if (plan != nullptr) {
                        plan->halls.push_back(workgrid::Inset(link, facade & far, p_.wallThickness));
                        const Rect west{strip.x0, cx, strip.z0, strip.z1};
                        const Rect east{cx + kCorridor, strip.x1, strip.z0, strip.z1};
                            if (!CutHomes(p_, *plan, workgrid::Inset(west, facade & (1U | far), p_.wallThickness), true, top, remaining_, true)) {
                            Store(workgrid::Inset(west, facade & (1U | far), p_.wallThickness), *plan, false, facade & (1U | far));
                        }
                        if (!CutHomes(p_, *plan, workgrid::Inset(east, facade & (2U | far), p_.wallThickness), false, top, remaining_, true)) {
                            Store(workgrid::Inset(east, facade & (2U | far), p_.wallThickness), *plan, false, facade & (2U | far));
                        }
                    } else {
                        score += static_cast<float>(n) * ((2.0F * static_cast<float>(std::min(side, kDeep))) - (kAisle * kCorridor));
                    }
                    x = x1;
                    continue;
                }
                if (plan != nullptr) {
                    const LabRect rect = workgrid::Inset(strip, facade, p_.wallThickness);
                    if (!windows || !CutHomes(p_, *plan, rect, dir < 0, top, remaining_)) {
                        Lockers(rect, dir < 0, *plan, facade);
                    }
                } else if (windows && wide >= 3.0F && static_cast<float>(n) - p_.wallThickness >= shallowest_) {
                    score += wide * static_cast<float>(std::min(n, kDeep) - (3 * std::max(0, n - kDeep)));
                } else {
                    score -= 0.3F * wide * static_cast<float>(n);
                }
            }
            x = x1;
        }
    };
    // The outer sides first: they have the windows.
    for (const Rect& corridor : corridors) {
        strips(corridor, corridor.z0 >= core.z1 ? 1 : -1);
    }
    for (const Rect& corridor : corridors) {
        strips(corridor, corridor.z0 >= core.z1 ? -1 : 1);
    }
    // Whatever no corridor reaches: shut rooms.
    for (const Rect& rest : RectsWhere(p_.lotWidth, p_.lotDepth, [&](int x, int z) { return free(x, z); })) {
        // Windows lost to a shut room cost more than a dark one.
        score -= (workgrid::FacadeOf(rest, room) != 0 ? 1.5F : kAisle) * static_cast<float>((rest.x1 - rest.x0) * (rest.z1 - rest.z0));
        if (plan != nullptr && rest.x1 - rest.x0 >= 2 && rest.z1 - rest.z0 >= 2) {
            Store(workgrid::Inset(rest, workgrid::FacadeOf(rest, room), p_.wallThickness), *plan, false, workgrid::FacadeOf(rest, room));
        }
    }
    if (plan != nullptr) {
        const LabRect inside = workgrid::Inside(first, room, p_.wallThickness);
        plan->corridor = true;
        plan->corridorZ0 = static_cast<float>(first.z0);
        plan->corridorZ1 = static_cast<float>(first.z1);
        plan->corridorX0 = inside.x0;
        plan->corridorX1 = inside.x1;
        for (std::size_t i = 1; i < corridors.size(); ++i) {
            plan->halls.push_back(workgrid::Inside(corridors[i], room, p_.wallThickness));
        }
        for (const Rect& link : links) {
            plan->halls.push_back(workgrid::Inset(link, 0U, p_.wallThickness));
        }
    }
    return true;
}

// Tenants' store rooms off a corridor, about 6 m wide each.
void TowerHomes::Lockers(const LabRect& rect, bool doorOnPlusZ, LabFloorPlan& plan, std::uint8_t facade) {
    const int count = std::max(1, static_cast<int>(std::lround(rect.Width() / 6.0F)));
    const float wide = rect.Width() / static_cast<float>(count);
    for (int i = 0; i < count; ++i) {
        LabRect part = rect;
        part.x0 = rect.x0 + (wide * static_cast<float>(i));
        part.x1 = part.x0 + wide;
        const std::size_t before = plan.units.size();
        const auto ends = static_cast<std::uint8_t>((i == 0 ? facade & 1U : 0U) | (i == count - 1 ? facade & 2U : 0U));
        Store(part, plan, rect.Depth() >= 1.5F, static_cast<std::uint8_t>((facade & 12U) | ends));
        if (plan.units.size() > before) {
            plan.units.back().doorOnPlusZ = doorOnPlusZ;
        }
    }
}

// A store room: walled round; a tenants' one has a door onto the
// corridor on its +z side, a shut one (a riser) none.
void TowerHomes::Store(const LabRect& rect, LabFloorPlan& plan, bool door, std::uint8_t facade) {
    if (rect.Width() < 1.0F || rect.Depth() < 1.0F) {
        return;
    }
    LabUnit unit;
    unit.kind = LabSpace::Stock;
    unit.enclosure = LabEnclosure::Boxed;
    unit.facade = facade;
    unit.rect = rect;
    unit.doorX = door ? (rect.x0 + rect.x1) * 0.5F : rect.x0 - 1.0F;
    unit.doorOnPlusZ = true;
    unit.windowsOnPlusZ = true;
    unit.rooms = {{LabRoomKind::Whole, {0.0F, rect.Width(), 0.0F, rect.Depth()}}};
    plan.units.push_back(unit);
}

}  // namespace mechapunk
