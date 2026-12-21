// The building lab's styles: what lots each accepts, its own defaults, and
// the masses its architect puts on a lot. See KitPlan.hpp.

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

#include "mechapunk/sim/architect/KitPlan.hpp"

namespace mechapunk {
namespace {

using enum LabStyle;

// The ranges of the home and office styles take in the game's lot (26 by 22)
// and every floor count the game gives them (task S, step S1).
// REQ-114
constexpr std::array<StyleRules, kLabStyles> kRules{{
    {.name = "dorm", .minWidth = 14, .maxWidth = 80, .minDepth = 10, .maxDepth = 22,
     .minFloors = 1, .maxFloors = 40, .kit = FacadeKit::Punched, .shopfront = true},
    {.name = "apartment slab", .minWidth = 24, .maxWidth = 96, .minDepth = 12, .maxDepth = 22,
     .minFloors = 1, .maxFloors = 40, .kit = FacadeKit::Punched, .shopfront = true},
    {.name = "setback block", .minWidth = 20, .maxWidth = 60, .minDepth = 18, .maxDepth = 32,
     .minFloors = 2, .maxFloors = 40, .kit = FacadeKit::Punched, .shopfront = true},
    {.name = "terraced", .minWidth = 16, .maxWidth = 60, .minDepth = 18, .maxDepth = 30,
     .minFloors = 3, .maxFloors = 40, .kit = FacadeKit::Punched, .shopfront = true},
    {.name = "deck access", .minWidth = 20, .maxWidth = 80, .minDepth = 12, .maxDepth = 22,
     .minFloors = 2, .maxFloors = 16, .kit = FacadeKit::Punched, .deck = true},
    {.name = "point tower", .minWidth = 22, .maxWidth = 40, .minDepth = 22, .maxDepth = 40,
     .minFloors = 8, .maxFloors = 40, .kit = FacadeKit::Punched, .shopfront = true},
    {.name = "skyscraper", .minWidth = 26, .maxWidth = 80, .minDepth = 22, .maxDepth = 80,
     .minFloors = 16, .maxFloors = 90, .kit = FacadeKit::Panoramic, .shopfront = true},
    {.name = "tower cluster", .minWidth = 26, .maxWidth = 90, .minDepth = 22, .maxDepth = 50,
     .minFloors = 8, .maxFloors = 60, .kit = FacadeKit::Punched, .shopfront = true},
    {.name = "office tower", .minWidth = 24, .maxWidth = 60, .minDepth = 20, .maxDepth = 40,
     .minFloors = 1, .maxFloors = 40, .kit = FacadeKit::Panoramic, .shopfront = true},
    {.name = "workshop shed", .minWidth = 20, .maxWidth = 60, .minDepth = 20, .maxDepth = 40,
     .minFloors = 1, .maxFloors = 3, .kit = FacadeKit::Ribbon},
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

// Where a megatower stands: its footprint (`width` by `depth` centred on
// `cx`, `cz`; keep 1 m free round it) from floor `first` to `end`.
struct TowerSite {
    int cx;
    int cz;
    int width;
    int depth;
    std::uint32_t first;
    std::uint32_t end;
};

// Splits `length` into 2 halves or 3 parts mirrored about the middle:
// two sides of 28-37 % each (at least 8 m) round a middle part.
std::vector<int> Split(int length, int parts, const KitParams& p, std::uint32_t salt) {
    if (parts == 2) {
        return {0, length / 2, length};
    }
    const int side = std::clamp((length * static_cast<int>(28U + (Pick(p.seed, salt) % 10U))) / 100, 8, (length - 8) / 2);
    return {0, side, length - side, length};
}

// The rank of each cell of a megatower's grid (row by row, back first):
// how many steps it ends under the tallest body, by the tower's shape.
std::vector<int> Ranks(TowerShape shape, int columns, int rows, std::uint32_t roll) {
    std::vector<int> ranks(static_cast<std::size_t>(columns * rows), 0);
    const auto at = [&](int column, int row) -> int& { return ranks.at(static_cast<std::size_t>((row * columns) + column)); };
    switch (shape) {
        case TowerShape::FromSeed:
        case TowerShape::Level: break;
        case TowerShape::Pyramid:
            for (int row = 0; row < rows; ++row) {
                for (int column = 0; column < columns; ++column) {
                    at(column, row) = (columns == 3 && column != 1 ? 1 : 0) + (rows == 3 && row != 1 ? 1 : 0);
                }
            }
            break;
        case TowerShape::Ramp: {
            // Rising across the street or back from it; low end by the seed.
            const bool alongX = roll % 2U == 0U;
            const bool flip = (roll >> 1U) % 2U == 0U;
            for (int row = 0; row < rows; ++row) {
                for (int column = 0; column < columns; ++column) {
                    const int step = alongX ? column : rows - 1 - row;
                    const int last = alongX ? columns - 1 : rows - 1;
                    at(column, row) = flip ? last - step : step;
                }
            }
            break;
        }
        case TowerShape::Spiral: {
            // The ring clockwise from a corner the seed picks, the last cell
            // tallest; a 3 x 3 grid's middle stands above them all.
            std::vector<std::pair<int, int>> ring;
            for (int column = 0; column < columns; ++column) {
                ring.emplace_back(column, 0);
            }
            for (int row = 1; row < rows; ++row) {
                ring.emplace_back(columns - 1, row);
            }
            for (int column = columns - 2; column >= 0; --column) {
                ring.emplace_back(column, rows - 1);
            }
            for (int row = rows - 2; row >= 1; --row) {
                ring.emplace_back(0, row);
            }
            const auto cells = static_cast<int>(ring.size());
            const int start = static_cast<int>(roll % static_cast<std::uint32_t>(cells));
            const bool middle = columns == 3 && rows == 3;
            for (int index = 0; index < cells; ++index) {
                const auto [column, row] = ring.at(static_cast<std::size_t>((start + index) % cells));
                at(column, row) = cells - index - (middle ? 0 : 1);
            }
            break;
        }
    }
    return ranks;
}

// A megatower: one mass made of several bodies welded together, so it
// reads as a cluster of towers that is one building. The footprint is cut
// into a grid (2 or 3 a side, mirrored about the middle), each cell a body.
// All bodies share one rhythm: tiers of 8 to 14 floors with 2-floor
// louvred waists between them at the same floors, set 2 m in on outer
// faces. How high each body goes follows the tower's shape (`Ranks`): a
// level, pyramid or ramp drops a whole tier a step; a spiral climbs a few
// floors a step round the ring. Bodies of the same rank standing alike
// share facades and their outer faces' 1 m moves, so a pyramid or a level
// tower is mirrored.
void MegaTower(const KitParams& p, Massing& m, const TowerSite& site, bool offices, std::uint32_t salt) {
    if (site.end <= site.first + 4U) {
        m.Centred(site.cx, site.cz, site.width, site.depth, site.first, site.end);
        return;
    }
    const int x0 = site.cx - (site.width / 2);
    const int z0 = site.cz - (site.depth / 2);
    const int columns = site.width >= 45 ? 3 : 2;
    const int rows = site.depth >= 45 ? 3 : 2;
    const std::vector<int> xs = Split(site.width, columns, p, salt + 1U);
    const std::vector<int> zs = Split(site.depth, rows, p, salt + 11U);
    const std::array<FacadeKit, 3> kits =
        offices ? std::array{FacadeKit::Panoramic, FacadeKit::Ribbon, FacadeKit::Grid}
                : std::array{FacadeKit::Ribbon, FacadeKit::Grid, FacadeKit::Ribbon};
    // The shared rhythm: solid tiers, a waist after each but the last.
    struct Tier {
        std::uint32_t first, end;
    };
    std::vector<Tier> tiers;
    for (std::uint32_t floor = site.first; floor < site.end;) {
        std::uint32_t height = 8U + (Pick(p.seed, salt + 20U + static_cast<std::uint32_t>(tiers.size())) % 7U);
        if (site.end - floor < height + 8U) {
            height = site.end - floor;
        }
        tiers.push_back({.first = floor, .end = floor + height});
        floor += height + (floor + height < site.end ? 2U : 0U);
    }
    TowerShape shape = p.towerShape;
    if (shape == TowerShape::FromSeed) {
        shape = static_cast<TowerShape>(1U + (Pick(p.seed, salt + 30U) % 4U));
    }
    const std::vector<int> ranks = Ranks(shape, columns, rows, Pick(p.seed, salt + 31U));
    const int highest = std::ranges::max(ranks);
    // A spiral's step: the tower's height spread over its ranks, 2 to 5 floors.
    const auto spiralStep =
        std::clamp(static_cast<int>(site.end - site.first) / (2 * std::max(1, highest)), 2, 5);
    for (int row = 0; row < rows; ++row) {
        for (int column = 0; column < columns; ++column) {
            const int cx0 = x0 + xs.at(static_cast<std::size_t>(column));
            const int cx1 = x0 + xs.at(static_cast<std::size_t>(column) + 1U);
            const int cz0 = z0 + zs.at(static_cast<std::size_t>(row));
            const int cz1 = z0 + zs.at(static_cast<std::size_t>(row) + 1U);
            const bool west = column == 0;
            const bool east = column == columns - 1;
            const bool back = row == 0;
            const bool front = row == rows - 1;
            const int rank = ranks.at(static_cast<std::size_t>((row * columns) + column));
            // Where this body's roof is.
            std::uint32_t top = site.end;
            if (shape == TowerShape::Spiral) {
                // A short tower of many bodies: a body the step takes down
                // to its base or past it is not built (unsigned floors would
                // wrap below the base).
                const auto drop = static_cast<std::uint32_t>(rank * spiralStep);
                if (drop >= site.end - site.first) {
                    continue;
                }
                top = site.end - drop;
            } else {
                const std::size_t drop = std::min(static_cast<std::size_t>(rank), tiers.size() - 1U);
                top = tiers.at(tiers.size() - 1U - drop).end;
            }
            // Bodies standing alike roll alike: the rank and which way out.
            const bool outX = columns == 3 && column != 1;
            const bool outZ = rows == 3 && row != 1;
            const auto kind = (static_cast<std::uint32_t>(rank) * 4U) + (outX ? 1U : 0U) + (outZ ? 2U : 0U);
            int offset = 0;
            FacadeKit last = FacadeKit::Blank;
            for (std::size_t tier = 0; tier < tiers.size() && tiers.at(tier).first < top; ++tier) {
                const std::uint32_t roll = Pick(p.seed, salt + 100U + (kind * 37U) + static_cast<std::uint32_t>(tier));
                offset = std::clamp(offset + static_cast<int>(roll % 3U) - 1, -1, 1);
                const auto out = [&](bool outside) { return outside ? offset : 0; };
                FacadeKit kit = kits.at((roll >> 4U) % 3U);
                if (kit == last) {
                    kit = kits.at(((roll >> 4U) + 1U) % 3U);
                }
                last = kit;
                const Tier& t = tiers.at(tier);
                // The next tier goes on only if 3 floors of it fit under the
                // roof; else this one rises to the roof over the waist.
                const bool next = tier + 1U < tiers.size() && tiers.at(tier + 1U).first + 3U <= top;
                const std::uint32_t end = next ? t.end : top;
                m.AddFacade(cx0 - out(west), cx1 + out(east), cz0 - out(back), cz1 + out(front), t.first, end, kit);
                if (next) {
                    const auto in = [](bool outside) { return outside ? 2 : 0; };
                    m.AddFacade(cx0 + in(west), cx1 - in(east), cz0 + in(back), cz1 - in(front), t.end,
                                tiers.at(tier + 1U).first, FacadeKit::Louvres);
                }
            }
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
            params.towerShare = 0.9F;
            params.crownSteps = 0;
            break;
        case PointTower: params.podiumFloors = 2; params.towerShare = 0.9F; params.crownSteps = 0; break;
        case TwinTowers: params.podiumFloors = 3; params.towerShare = 0.9F; params.crownSteps = 0; break;
        case OfficeTower: params.floorHeight = 3.6F; params.towerShare = 0.9F; params.crownSteps = 0; break;
        case Dorm:
        case Slab: params.crownSteps = 0; break;
        case Setback: params.setbackEvery = 5; params.setbackStep = 3; params.crownSteps = 0; break;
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
        case Gallery: params.windowWidth = 1.2F; params.crownSteps = 0; break;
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

// REQ-038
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
            // Once the lot is too shallow for another step, the last tier
            // rises to the roof.
            for (std::uint32_t first = 0, tier = 0; first < f; first += p.setbackEvery, ++tier) {
                int in = p.setbackStep * static_cast<int>(tier);
                const bool last = tier > 0 && d - in - (in / 2) < 10;
                in = last ? in - p.setbackStep : in;
                m.Add(0, w, in / 2, d - in, first, last ? f : std::min(f, first + p.setbackEvery));
                if (last) {
                    break;
                }
            }
            break;
        case Terraced:
            // A solid base on the street; above it, the floors step back in
            // terraces every few floors.
            m.Add(0, w, 0, d, 0, podium);
            for (std::uint32_t first = podium, tier = 1; first < f; first += p.setbackEvery, ++tier) {
                int in = p.setbackStep * static_cast<int>(tier);
                const bool last = d - in < 12;
                in = last ? in - p.setbackStep : in;
                m.Add(0, w, 0, d - in, first, last ? f : std::min(f, first + p.setbackEvery));
                if (last) {
                    break;
                }
            }
            break;
        case Gallery:
            // The walkways stand in front of the block, inside the lot.
            m.Add(0, w, 0, d - 2, 0, f);
            break;
        case PointTower:
        case Skyscraper:
        case OfficeTower:
        case TwinTowers: {
            // A podium on the street and on it one megatower filling most of
            // the lot.
            const std::uint32_t base = p.style == OfficeTower ? std::min(1U, f - 1) : podium;
            m.Add(0, w, 0, d, 0, base);
            const int width = std::min(Share(w, p.towerShare), w - 2);
            const int depth = std::min(Share(d, p.towerShare), d - 2);
            MegaTower(p, m, {.cx = w / 2, .cz = d / 2, .width = width, .depth = depth, .first = base, .end = f},
                      p.style == Skyscraper || p.style == OfficeTower, 1U);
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
