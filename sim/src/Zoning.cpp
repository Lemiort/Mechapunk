// The middle of the city (construction.zoning): `ZoningOf` gives the mean of
// its intersections, which the nightly review (Construction.cpp) and the
// street planner (Streets.cpp) read to keep homes west of it and workplaces
// east of it. It moved out of Construction.cpp unchanged to keep the
// construction module small (task S5b).

#include "mechapunk/sim/City.hpp"
#include "mechapunk/sim/Construction.hpp"

namespace mechapunk::sim {

Zoning ZoningOf(const City& city) {
    Zoning zoning;
    if (city.nodes.empty()) {
        return zoning;
    }
    for (const CityNode& node : city.nodes) {
        zoning.x += node.x;
        zoning.z += node.z;
    }
    const auto count = static_cast<std::int64_t>(city.nodes.size());
    zoning.x /= count;
    zoning.z /= count;
    return zoning;
}

}  // namespace mechapunk::sim
