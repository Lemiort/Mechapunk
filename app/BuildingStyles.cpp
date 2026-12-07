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
    // A block that wears its own facade.
    void AddFacade(int x0, int x1, int z0, int z1, std::uint32_t first, std::uint32_t end, FacadeKit kit) {
        const std::size_t before = masses_.size();
        Add(x0, x1, z0, z1, first, end);
        if (masses_.size() > before) {
            masses_.back().ownFacade = true;
            masses_.back().facade = kit;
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

// A stable hash for the architect's choices.
std::uint32_t Pick(std::uint32_t seed, std::uint32_t salt) {
    std::uint32_t hash = (seed * 2654435761U) ^ (salt * 2246822519U);
    hash ^= hash >> 15U;
    hash *= 2246822519U;
    hash ^= hash >> 13U;
    hash *= 3266489917U;
    hash ^= hash >> 16U;
    return hash;
}

// Service shafts beside a megatower, in meters.
constexpr int kShaft = 5;

// Where a megatower stands: centred on `cx`, `cz`, its blocks at most
// `width` by `depth`, from floor `first` to `end`.
struct TowerSite {
    int cx;
    int cz;
    int width;
    int depth;
    std::uint32_t first;
    std::uint32_t end;
};

// A megatower: blocks of six to twelve floors stacked, each its own size
// and shifted off the one below so the upper ones overhang (the kit props
// them with braces); a narrower machine floor of louvres between blocks;
// one or two service shafts up its sides (along x, or along z for twin
// towers) rising three floors past it. Each block wears its own facade:
// panoramic glass, strip windows or a concrete grid.
void MegaTower(const KitParams& p, Massing& m, const TowerSite& site, bool shaftsAlongX, bool offices,
               std::uint32_t salt) {
    if (site.end <= site.first) {
        return;
    }
    const int x0 = site.cx - (site.width / 2);
    const int z0 = site.cz - (site.depth / 2);
    const std::uint32_t shafts = 1U + (Pick(p.seed, salt) % 2U);
    const int shift = static_cast<int>(Pick(p.seed, salt + 1U) % 5U) - 2;
    for (std::uint32_t shaft = 0; shaft < shafts; ++shaft) {
        if (shaftsAlongX) {
            const int length = std::max(6, (site.depth * 2) / 5);
            const int sx = shaft == 0 ? x0 - kShaft : x0 + site.width;
            const int sz = site.cz + shift - (length / 2);
            m.AddFacade(sx, sx + kShaft, sz, sz + length, site.first, site.end + 3, FacadeKit::Blank);
        } else {
            const int length = std::max(6, (site.width * 2) / 5);
            const int sz = shaft == 0 ? z0 - kShaft : z0 + site.depth;
            const int sx = site.cx + shift - (length / 2);
            m.AddFacade(sx, sx + length, sz, sz + kShaft, site.first, site.end + 3, FacadeKit::Blank);
        }
    }
    const std::array<FacadeKit, 3> kits =
        offices ? std::array{FacadeKit::Panoramic, FacadeKit::Ribbon, FacadeKit::Grid}
                : std::array{FacadeKit::Ribbon, FacadeKit::Grid, FacadeKit::Ribbon};
    // The blocks first: each from 6 m narrower to 2 m wider than the one
    // below, and standing out past it by 1 m at most.
    struct Block {
        int x0, x1, z0, z1;
        std::uint32_t first, end;
        FacadeKit kit;
    };
    std::vector<Block> blocks;
    Block below{.x0 = x0, .x1 = x0 + site.width, .z0 = z0, .z1 = z0 + site.depth};
    const auto place = [](int lowest, int highest, int size, std::uint32_t roll) {
        return highest <= lowest ? lowest : lowest + static_cast<int>(roll % static_cast<std::uint32_t>(highest - lowest + 1));
    };
    FacadeKit last = FacadeKit::Blank;
    std::uint32_t floor = site.first;
    for (std::uint32_t index = 0; floor < site.end; ++index) {
        const std::uint32_t roll = Pick(p.seed, salt + 10U + index);
        std::uint32_t height = 6U + (roll % 7U);
        if (site.end - floor < height + 5U) {
            height = site.end - floor;
        }
        const auto resize = [&](int size, int most, std::uint32_t bits) {
            const int change = index == 0 ? -static_cast<int>(bits % 5U) : static_cast<int>(bits % 9U) - 6;
            return std::clamp(size + change, 8, most);
        };
        const int lowX = std::max(x0, below.x0 - 1);
        const int highX = std::min(x0 + site.width, below.x1 + 1);
        const int lowZ = std::max(z0, below.z0 - 1);
        const int highZ = std::min(z0 + site.depth, below.z1 + 1);
        const int width = std::min(resize(below.x1 - below.x0, site.width, roll >> 4U), highX - lowX);
        const int depth = std::min(resize(below.z1 - below.z0, site.depth, roll >> 9U), highZ - lowZ);
        const int bx = place(lowX, highX - width, width, roll >> 14U);
        const int bz = place(lowZ, highZ - depth, depth, roll >> 19U);
        FacadeKit kit = kits.at((roll >> 24U) % 3U);
        if (kit == last) {
            kit = kits.at(((roll >> 24U) + 1U) % 3U);
        }
        last = kit;
        Block block{.x0 = bx, .x1 = bx + width, .z0 = bz, .z1 = bz + depth, .first = floor, .end = floor + height,
                    .kit = kit};
        floor += height;
        if (site.end - floor >= 6U) {
            floor += 2;  // A machine floor follows.
        }
        blocks.push_back(block);
        below = block;
    }
    // Then the machine floors between them: 2 m inside both neighbours.
    for (std::size_t index = 0; index < blocks.size(); ++index) {
        const Block& block = blocks.at(index);
        m.AddFacade(block.x0, block.x1, block.z0, block.z1, block.first, block.end, block.kit);
        if (index + 1 < blocks.size() && blocks.at(index + 1).first > block.end) {
            const Block& next = blocks.at(index + 1);
            const int nx0 = std::max(block.x0, next.x0) + 2;
            const int nx1 = std::min(block.x1, next.x1) - 2;
            const int nz0 = std::max(block.z0, next.z0) + 2;
            const int nz1 = std::min(block.z1, next.z1) - 2;
            m.AddFacade(nx0, std::max(nx1, nx0 + 4), nz0, std::max(nz1, nz0 + 4), block.end, next.first,
                        FacadeKit::Louvres);
        }
    }
}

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
        case FacadeKit::Louvres: return "louvres";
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
            params.towerShare = 0.7F;
            params.crownSteps = 0;
            break;
        case PointTower: params.podiumFloors = 2; params.towerShare = 0.75F; params.crownSteps = 0; break;
        case TwinTowers: params.podiumFloors = 3; params.towerShare = 0.8F; params.crownSteps = 0; break;
        case OfficeTower: params.floorHeight = 3.6F; params.towerShare = 0.8F; params.crownSteps = 0; break;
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
        case Skyscraper:
        case OfficeTower: {
            // A podium on the street and a megatower on it, its shafts on
            // its east and west sides.
            const std::uint32_t base = p.style == OfficeTower ? std::min(1U, f - 1) : podium;
            m.Add(0, w, 0, d, 0, base);
            const int width = std::min(Share(w, p.towerShare), w - (2 * kShaft) - 2);
            const int depth = std::min(Share(d, p.towerShare), d - 2);
            MegaTower(p, m, {.cx = w / 2, .cz = d / 2, .width = width, .depth = depth, .first = base, .end = f}, true,
                      p.style != PointTower, 1U);
            break;
        }
        case TwinTowers: {
            // Two megatowers on one podium, their shafts front and back, and
            // a glass bridge between them two thirds up.
            m.Add(0, w, 0, d, 0, podium);
            const int width = std::min(Share(w / 2, p.towerShare), (w / 2) - 2);
            const int depth = std::min(Share(d, p.towerShare), d - (2 * kShaft) - 2);
            MegaTower(p, m, {.cx = w / 4, .cz = d / 2, .width = width, .depth = depth, .first = podium, .end = f}, false,
                      false, 1U);
            MegaTower(p, m, {.cx = (3 * w) / 4, .cz = d / 2, .width = width, .depth = depth, .first = podium, .end = f},
                      false, false, 101U);
            const std::uint32_t bridge = podium + (((f - podium) * 2) / 3);
            m.Add(w / 4, (3 * w) / 4, (d / 2) - 3, (d / 2) + 3, bridge, std::min(f, bridge + 2), MassKind::Glass);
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
