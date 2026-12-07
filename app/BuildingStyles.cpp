// The building lab's styles: what lots each accepts, its own defaults, and
// the masses its architect puts on a lot. See BuildingKit.hpp.

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

#include "BuildingKit.hpp"

namespace mechapunk {
namespace {

using enum LabStyle;

constexpr std::array<StyleRules, kLabStyles> kRules{{
    {.name = "dorm", .minWidth = 14, .maxWidth = 80, .minDepth = 10, .maxDepth = 16,
     .minFloors = 2, .maxFloors = 12, .kit = FacadeKit::Punched, .shopfront = true},
    {.name = "apartment slab", .minWidth = 24, .maxWidth = 96, .minDepth = 12, .maxDepth = 18,
     .minFloors = 4, .maxFloors = 16, .kit = FacadeKit::Punched, .shopfront = true},
    {.name = "setback block", .minWidth = 20, .maxWidth = 60, .minDepth = 18, .maxDepth = 32,
     .minFloors = 6, .maxFloors = 24, .kit = FacadeKit::Punched, .shopfront = true},
    {.name = "terraced", .minWidth = 16, .maxWidth = 60, .minDepth = 18, .maxDepth = 30,
     .minFloors = 6, .maxFloors = 14, .kit = FacadeKit::Punched, .shopfront = true},
    {.name = "deck access", .minWidth = 20, .maxWidth = 80, .minDepth = 12, .maxDepth = 16,
     .minFloors = 3, .maxFloors = 10, .kit = FacadeKit::Punched, .deck = true},
    {.name = "point tower", .minWidth = 22, .maxWidth = 40, .minDepth = 22, .maxDepth = 40,
     .minFloors = 8, .maxFloors = 40, .kit = FacadeKit::Punched, .shopfront = true},
    {.name = "skyscraper", .minWidth = 40, .maxWidth = 80, .minDepth = 40, .maxDepth = 80,
     .minFloors = 30, .maxFloors = 90, .kit = FacadeKit::Panoramic, .shopfront = true},
    {.name = "twin towers", .minWidth = 50, .maxWidth = 90, .minDepth = 30, .maxDepth = 50,
     .minFloors = 20, .maxFloors = 60, .kit = FacadeKit::Punched, .shopfront = true},
    {.name = "office tower", .minWidth = 24, .maxWidth = 60, .minDepth = 20, .maxDepth = 40,
     .minFloors = 8, .maxFloors = 30, .kit = FacadeKit::Panoramic, .shopfront = true},
    {.name = "workshop shed", .minWidth = 20, .maxWidth = 60, .minDepth = 20, .maxDepth = 40,
     .minFloors = 1, .maxFloors = 2, .kit = FacadeKit::Ribbon},
    {.name = "mall", .minWidth = 60, .maxWidth = 120, .minDepth = 40, .maxDepth = 80,
     .minFloors = 2, .maxFloors = 4, .kit = FacadeKit::Blank},
    {.name = "mini-market", .minWidth = 10, .maxWidth = 18, .minDepth = 10, .maxDepth = 14,
     .minFloors = 1, .maxFloors = 2, .kit = FacadeKit::Deco, .shopfront = true},
    {.name = "cinema", .minWidth = 30, .maxWidth = 40, .minDepth = 40, .maxDepth = 50,
     .minFloors = 3, .maxFloors = 4, .kit = FacadeKit::Blank},
    {.name = "theater", .minWidth = 32, .maxWidth = 40, .minDepth = 44, .maxDepth = 56,
     .minFloors = 4, .maxFloors = 6, .kit = FacadeKit::Deco},
    {.name = "police station", .minWidth = 30, .maxWidth = 30, .minDepth = 24, .maxDepth = 24,
     .minFloors = 3, .maxFloors = 3, .kit = FacadeKit::Deco},
    {.name = "hospital", .minWidth = 50, .maxWidth = 90, .minDepth = 40, .maxDepth = 70,
     .minFloors = 4, .maxFloors = 12, .kit = FacadeKit::Deco},
    {.name = "warehouse", .minWidth = 40, .maxWidth = 120, .minDepth = 40, .maxDepth = 90,
     .minFloors = 2, .maxFloors = 3, .kit = FacadeKit::Ribbon},
    {.name = "factory", .minWidth = 40, .maxWidth = 100, .minDepth = 40, .maxDepth = 80,
     .minFloors = 2, .maxFloors = 4, .kit = FacadeKit::Ribbon},
}};

class Massing {
public:
    Massing(const KitParams& params, std::vector<Mass>& masses)
        : width_(params.lotWidth), depth_(params.lotDepth), masses_(masses) {}

    void Add(int x0, int x1, int z0, int z1, std::uint32_t first, std::uint32_t end,
             MassKind kind = MassKind::Block) {
        x0 = std::clamp(x0, 0, width_);
        x1 = std::clamp(x1, 0, width_);
        z0 = std::clamp(z0, 0, depth_);
        z1 = std::clamp(z1, 0, depth_);
        if (x1 - x0 >= 2 && z1 - z0 >= 2 && end > first) {
            masses_.push_back({.x0 = x0, .x1 = x1, .z0 = z0, .z1 = z1, .firstFloor = first,
                               .endFloor = end, .kind = kind});
        }
    }
    // A box of `w` by `d` centred on the lot at `cx`, `cz`.
    void Centred(int cx, int cz, int w, int d, std::uint32_t first, std::uint32_t end,
                 MassKind kind = MassKind::Block) {
        Add(cx - (w / 2), cx - (w / 2) + w, cz - (d / 2), cz - (d / 2) + d, first, end, kind);
    }

private:
    int width_;
    int depth_;
    std::vector<Mass>& masses_;
};

// The truck yard in front of a warehouse, in meters.
constexpr int kYard = 18;

// Art deco tops: the last floors of each block nothing stands on step in
// on every side, two floors a step, `crownSteps` times, while the step
// leaves at least 6 m.
void Ziggurat(const KitParams& p, std::vector<Mass>& masses) {
    if (p.crownSteps == 0) {
        return;
    }
    const std::size_t count = masses.size();
    for (std::size_t index = 0; index < count; ++index) {
        Mass mass = masses[index];
        if (mass.kind != MassKind::Block) {
            continue;
        }
        const bool covered = std::ranges::any_of(masses, [&](const Mass& other) {
            return other.firstFloor == mass.endFloor && other.x0 < mass.x1 && other.x1 > mass.x0 &&
                   other.z0 < mass.z1 && other.z1 > mass.z0;
        });
        if (covered) {
            continue;
        }
        std::uint32_t steps = 0;
        while (steps < p.crownSteps && mass.endFloor - mass.firstFloor > (2 * (steps + 1)) + 2 &&
               std::min(mass.x1 - mass.x0, mass.z1 - mass.z0) - (4 * static_cast<int>(steps + 1)) >= 6) {
            ++steps;
        }
        if (steps == 0) {
            continue;
        }
        const std::uint32_t top = mass.endFloor;
        masses[index].endFloor = top - (2 * steps);
        for (std::uint32_t step = 1; step <= steps; ++step) {
            const int in = 2 * static_cast<int>(step);
            const std::uint32_t first = top - (2 * (steps - step + 1));
            masses.push_back({.x0 = mass.x0 + in, .x1 = mass.x1 - in, .z0 = mass.z0 + in, .z1 = mass.z1 - in,
                              .firstFloor = first, .endFloor = first + 2, .kind = MassKind::Block});
        }
    }
}

int Share(int side, float share) {
    return std::max(8, static_cast<int>(std::lround(static_cast<float>(side) * share)));
}

}  // namespace

const char* FacadeKitName(FacadeKit kit) {
    switch (kit) {
        case FacadeKit::Punched: return "punched windows";
        case FacadeKit::Ribbon: return "ribbon windows";
        case FacadeKit::Curtain: return "curtain wall";
        case FacadeKit::Grid: return "structural grid";
        case FacadeKit::Fins: return "glass with fins";
        case FacadeKit::Blank: return "blank walls";
        case FacadeKit::Deco: return "art deco piers";
        case FacadeKit::Panoramic: return "panoramic glass";
    }
    return "?";
}

const StyleRules& RulesOf(LabStyle style) {
    return kRules.at(static_cast<std::size_t>(style));
}

KitParams DefaultsOf(LabStyle style) {
    const StyleRules& rules = RulesOf(style);
    KitParams params;
    params.style = style;
    params.lotWidth = (rules.minWidth + rules.maxWidth) / 2;
    params.lotDepth = (rules.minDepth + rules.maxDepth) / 2;
    params.floors = (rules.minFloors + rules.maxFloors) / 2;
    switch (style) {
        case Dorm:
        case Slab:
        case Setback:
        case Terraced:
        case Gallery:
        case PointTower:
        case TwinTowers:
            // Homes: narrow tall sash windows in a plain wall, a wide pier
            // of wall between them.
            params.windowWidth = 1.05F;
            params.sill = 0.75F;
            params.head = 2.5F;
            break;
        default: break;
    }
    switch (style) {
        case Skyscraper:
            params.floorHeight = 3.6F;
            params.podiumFloors = 4;
            params.towerShare = 0.55F;
            params.setbackEvery = 18;
            params.setbackStep = 2;
            break;
        case PointTower: params.podiumFloors = 2; params.towerShare = 0.6F; break;
        case TwinTowers: params.podiumFloors = 3; params.towerShare = 0.7F; break;
        case OfficeTower: params.floorHeight = 3.6F; params.setbackStep = 4; break;
        case Setback: params.setbackEvery = 5; params.setbackStep = 3; break;
        case Terraced:
            params.podiumFloors = 4;
            params.setbackEvery = 2;
            params.setbackStep = 3;
            params.crownSteps = 0;
            break;
        case Shed: params.floorHeight = 6.0F; params.floors = 1; params.crownSteps = 0; break;
        case Mall: params.floorHeight = 4.5F; params.crownSteps = 0; break;
        case MiniMarket: params.floorHeight = 3.6F; params.floors = 1; params.crownSteps = 0; break;
        case Cinema: params.floorHeight = 4.0F; params.crownSteps = 0; break;
        case Theater: params.floorHeight = 4.0F; params.crownSteps = 0; break;
        case PoliceStation: params.windowWidth = 0.9F; params.sill = 1.2F; params.crownSteps = 1; break;
        case Hospital: params.windowWidth = 2.2F; params.wingWidth = 16; break;
        case Warehouse:
        case Factory: params.floorHeight = 4.5F; params.windowWidth = 2.4F; params.crownSteps = 0; break;
        case Gallery: params.windowWidth = 1.2F; break;
        default: break;
    }
    return params;
}

KitParams Clamped(KitParams params) {
    const StyleRules& rules = RulesOf(params.style);
    params.lotWidth = std::clamp(params.lotWidth, rules.minWidth, rules.maxWidth);
    params.lotDepth = std::clamp(params.lotDepth, rules.minDepth, rules.maxDepth);
    params.floors = std::clamp(params.floors, rules.minFloors, rules.maxFloors);
    params.podiumFloors = std::clamp(params.podiumFloors, 1U, std::max(1U, params.floors - 1));
    params.setbackEvery = std::max(params.setbackEvery, 1U);
    params.setbackStep = std::max(params.setbackStep, 1);
    params.towerShare = std::clamp(params.towerShare, 0.2F, 0.9F);
    params.wingWidth = std::clamp(params.wingWidth, 8, std::max(8, params.lotWidth / 3));
    return params;
}

std::vector<Mass> MassingOf(const KitParams& raw) {
    const KitParams p = Clamped(raw);
    std::vector<Mass> masses;
    Massing m(p, masses);
    const int w = p.lotWidth;
    const int d = p.lotDepth;
    const std::uint32_t f = p.floors;
    const std::uint32_t podium = p.podiumFloors;
    switch (p.style) {
        case Dorm:
        case Slab:
        case MiniMarket:
        case PoliceStation:
            m.Add(0, w, 0, d, 0, f);
            break;
        case Setback:
            // The street front steps back every few floors, the back by half.
            for (std::uint32_t first = 0, tier = 0; first < f; first += p.setbackEvery, ++tier) {
                const int in = p.setbackStep * static_cast<int>(tier);
                if (d - in - (in / 2) < 10) {
                    break;
                }
                m.Add(0, w, in / 2, d - in, first, std::min(f, first + p.setbackEvery));
            }
            break;
        case Terraced:
            // A solid base on the street; above it, the floors step back in
            // terraces every few floors.
            m.Add(0, w, 0, d, 0, podium);
            for (std::uint32_t first = podium, tier = 1; first < f; first += p.setbackEvery, ++tier) {
                const int in = p.setbackStep * static_cast<int>(tier);
                if (d - in < 8) {
                    break;
                }
                m.Add(0, w, 0, d - in, first, std::min(f, first + p.setbackEvery));
            }
            break;
        case Gallery:
            // The walkways stand in front of the block, inside the lot.
            m.Add(0, w, 0, d - 2, 0, f);
            break;
        case PointTower:
            m.Add(0, w, 0, d, 0, podium);
            m.Centred(w / 2, d / 2, Share(std::min(w, d), p.towerShare), Share(std::min(w, d), p.towerShare),
                      podium, f);
            break;
        case Skyscraper: {
            m.Add(0, w, 0, d, 0, podium);
            // The tower narrows at each setback, so it tapers toward the crown.
            int tw = Share(w, p.towerShare);
            int td = Share(d, p.towerShare);
            for (std::uint32_t first = podium; first < f; first += p.setbackEvery) {
                m.Centred(w / 2, d / 2, tw, td, first, std::min(f, first + p.setbackEvery));
                tw = std::max(12, tw - (2 * p.setbackStep));
                td = std::max(12, td - (2 * p.setbackStep));
            }
            break;
        }
        case TwinTowers: {
            m.Add(0, w, 0, d, 0, podium);
            const int tw = Share(w / 2, p.towerShare);
            const int td = Share(d, p.towerShare);
            m.Centred(w / 4, d / 2, tw, td, podium, f);
            m.Centred((3 * w) / 4, d / 2, tw, td, podium, f);
            const std::uint32_t bridge = podium + (((f - podium) * 2) / 3);
            const int inner0 = (w / 4) + (tw / 2);
            const int inner1 = ((3 * w) / 4) - (tw / 2);
            m.Add(inner0, inner1, (d / 2) - 4, (d / 2) + 4, bridge, std::min(f, bridge + 2), MassKind::Glass);
            break;
        }
        case OfficeTower: {
            const std::uint32_t top = std::min(2U, f - 1);
            m.Add(0, w, 0, d, 0, f - top);
            m.Add(p.setbackStep, w - p.setbackStep, p.setbackStep, d - p.setbackStep, f - top, f);
            break;
        }
        case Shed:
            m.Add(0, w, 0, d, 0, f, MassKind::Hall);
            break;
        case Mall: {
            // An atrium of glass on the street, a storey above the box, and
            // parking on the back of the roof.
            const int atrium = std::max(12, w / 4);
            m.Centred(w / 2, d - 6, atrium, 12, 0, f + 1, MassKind::Glass);
            m.Add(0, w, 0, d, 0, f);
            m.Add(2, w - 2, 2, d / 2, f, f + 1, MassKind::Open);
            break;
        }
        case Cinema: {
            const int lobby = 8;
            m.Add(0, w, d - lobby, d, 0, 2, MassKind::Glass);
            m.Add(0, w, 0, d - lobby, 0, f, MassKind::Hall);
            break;
        }
        case Theater: {
            // A lobby on the street, the auditorium behind, and the fly tower
            // over the stage at the back.
            // The lobby stands back behind its portico (see the kit).
            const int lobby = 10;
            m.Add(0, w, d - lobby, d - 3, 0, 2);
            m.Centred(w / 2, 9, std::max(16, w / 2), 18, 0, f, MassKind::Hall);
            m.Add(2, w - 2, 0, d - lobby, 0, std::max(2U, f - 2), MassKind::Hall);
            break;
        }
        case Hospital: {
            const int wing = p.wingWidth;
            m.Add(0, w, 0, d, 0, 1);
            m.Add(0, wing, 0, d, 1, f);
            m.Add(w - wing, w, 0, d, 1, f);
            m.Centred(w / 2, d / 2, w - (2 * wing), wing, 1, f);
            break;
        }
        case Warehouse:
            // A yard on the street for the trucks; the office in its corner
            // against the shed.
            m.Add(0, 16, d - kYard, d - kYard + 9, 0, 2);
            m.Add(0, w, 0, d - kYard, 0, f, MassKind::Hall);
            break;
        case Factory:
            m.Add(0, std::max(16, (w * 2) / 5), d - 10, d, 0, std::min(f + 1, 4U));
            m.Add(0, w, 0, d - 10, 0, f, MassKind::Hall);
            break;
    }
    Ziggurat(p, masses);
    return masses;
}

}  // namespace mechapunk
