// The megatower's masses: see MegaTower in Massing.hpp.

#include <algorithm>
#include <array>
#include <cstdint>
#include <utility>
#include <vector>

#include "Massing.hpp"

namespace mechapunk {
namespace {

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

}  // namespace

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

}  // namespace mechapunk
