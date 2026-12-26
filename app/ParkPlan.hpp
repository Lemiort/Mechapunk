#pragma once

// REQ-168
// REQ-289
// Where parks stand: on the free street front, as large as the free land lets
// them. Kept by squares of the city, and worked out again only beside the lots
// that came or went, so that a building which rises or falls costs a picture
// little.

#include <cstddef>
#include <cstdint>
#include <map>
#include <utility>
#include <vector>

#include "mechapunk/sim/City.hpp"
#include "mechapunk/sim/Land.hpp"

namespace mechapunk {

struct ParkLot {
    sim::LandRect lot;
    std::uint64_t stream{};  // Its own, so a park keeps its trees when others go.
};

class ParkPlan {
public:
    static constexpr std::int32_t kSquareMeters = 400;
    using Square = std::pair<std::int32_t, std::int32_t>;

    // Follows the city's streets and lots. Returns the squares whose parks
    // changed, in order.
    std::vector<Square> Update(const sim::City& city);
    [[nodiscard]] std::vector<ParkLot> In(Square square) const;

private:
    // The parks on one side of a street, by edge and side.
    using Side = std::pair<std::size_t, std::int32_t>;

    std::map<Side, std::vector<ParkLot>> parks_;
    std::vector<sim::LandRect> taken_;  // In order.
    std::size_t nodes_{0};
};

}  // namespace mechapunk
