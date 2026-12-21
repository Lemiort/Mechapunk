// Where the buildings stand and how tall they rise: RandomNodeInColumns picks
// an intersection, CentralityOf and Urbanity measure how central a node is and
// how much a city rises in its middle, and Lerp draws floors and jobs between
// them. It moved out of City.cpp unchanged to keep the generation module small
// (task X, step X4).

#include "CityInternal.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace mechapunk::sim::city_build {

// An intersection in the given columns. A node is full for generation when
// `FindFrontage` finds no room for the lot on it (task X, step X7c2), so this
// only draws the node; the caller's `StandOnStreet` decides whether it stands.
NodeId RandomNodeInColumns(const CityParams& params, Pcg32& random,
                           std::uint32_t firstColumn, std::uint32_t lastColumn) {
    const std::uint32_t column = random.UniformInt(firstColumn, lastColumn);
    const std::uint32_t row = random.UniformInt(0, params.gridSize - 1);
    return NodeId{(row * params.gridSize) + column};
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

namespace mechapunk::sim {

// REQ-170
double CentralityOf(const City& city, NodeId node) {
    if (city.nodes.empty()) {
        return 1.0;
    }
    std::int32_t minX = city.nodes.front().x;
    std::int32_t maxX = minX;
    std::int32_t minZ = city.nodes.front().z;
    std::int32_t maxZ = minZ;
    for (const CityNode& each : city.nodes) {
        minX = std::min(minX, each.x);
        maxX = std::max(maxX, each.x);
        minZ = std::min(minZ, each.z);
        maxZ = std::max(maxZ, each.z);
    }
    const double width = static_cast<double>(maxX) - static_cast<double>(minX);
    const double depth = static_cast<double>(maxZ) - static_cast<double>(minZ);
    const double half = 0.5 * std::hypot(width, depth);
    if (half <= 0.0) {
        return 1.0;
    }
    const CityNode& at = city.nodes[node.value];
    const double dx = static_cast<double>(at.x) - (static_cast<double>(minX) + (width / 2.0));
    const double dz = static_cast<double>(at.z) - (static_cast<double>(minZ) + (depth / 2.0));
    return std::clamp(1.0 - (std::hypot(dx, dz) / half), 0.0, 1.0);
}

}  // namespace mechapunk::sim
