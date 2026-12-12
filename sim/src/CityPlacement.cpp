// Where the buildings stand and how tall they rise: RandomNodeInColumns picks
// an intersection with a free corner, Centrality and Urbanity measure how
// central a node is and how much a city rises in its middle, and Lerp draws
// floors and jobs between them. It moved out of City.cpp unchanged to keep
// the generation module small (task X, step X4).

#include "CityInternal.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <numbers>
#include <stdexcept>
#include <vector>

namespace mechapunk::sim::city_build {

// An intersection in the given columns with a free corner, if one can be
// found in a few tries; its corner is then taken.
NodeId RandomNodeInColumns(const CityParams& params, Pcg32& random,
                           std::uint32_t firstColumn, std::uint32_t lastColumn,
                           std::vector<std::uint32_t>& buildingsAt) {
    constexpr std::uint32_t kCorners = 4;
    constexpr int kTries = 32;
    NodeId node{};
    bool found = false;
    for (int attempt = 0; attempt < kTries; ++attempt) {
        const std::uint32_t column = random.UniformInt(firstColumn, lastColumn);
        const std::uint32_t row = random.UniformInt(0, params.gridSize - 1);
        node = NodeId{(row * params.gridSize) + column};
        if (buildingsAt.at(node.value) < kCorners) {
            found = true;
            break;
        }
    }
    // Random probing can miss the last few free corners. Never take an
    // already full node: a fifth building there would be drawn outside the
    // block, on top of a neighbouring building's corner.
    if (!found) {
        for (std::uint32_t row = 0; row < params.gridSize && !found; ++row) {
            for (std::uint32_t column = firstColumn; column <= lastColumn; ++column) {
                const NodeId candidate{(row * params.gridSize) + column};
                if (buildingsAt.at(candidate.value) < kCorners) {
                    node = candidate;
                    found = true;
                    break;
                }
            }
        }
    }
    if (!found) {
        throw std::logic_error("Generated city has no free corners");
    }
    ++buildingsAt.at(node.value);
    return node;
}

// How close an intersection is to the middle of the grid: 1 at the middle,
// 0 at the corners.
double Centrality(NodeId node, std::uint32_t gridSize) {
    const double half = (static_cast<double>(gridSize) - 1.0) / 2.0;
    if (half <= 0.0) {
        return 1.0;
    }
    const double dx = static_cast<double>(node.value % gridSize) - half;
    const double dz = static_cast<double>(node.value / gridSize) - half;
    return std::clamp(1.0 - (std::sqrt((dx * dx) + (dz * dz)) / (half * std::numbers::sqrt2)),
                      0.0, 1.0);
}

// How much a city of `residents` rises in the middle: towns of up to
// kTownResidents keep every building low; from kCityResidents up the middle
// reaches full height.
constexpr double kTownResidents = 500.0;
constexpr double kCityResidents = 6000.0;
double Urbanity(std::uint32_t residents) {
    return std::clamp((static_cast<double>(residents) - kTownResidents) /
                          (kCityResidents - kTownResidents),
                      0.0, 1.0);
}

// A whole number between `edge` and `central` by centrality.
std::uint32_t Lerp(std::uint32_t edge, std::uint32_t central, double centrality) {
    return edge + static_cast<std::uint32_t>(
                      std::lround(static_cast<double>(central - edge) * centrality));
}

}  // namespace mechapunk::sim::city_build
