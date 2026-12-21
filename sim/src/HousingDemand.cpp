// What a new habitat is asked to build (task S5b): per market class, the
// share of that class's homes that are let, so a class robots live in keeps
// being built while an empty one waits. The homes are counted the way
// `SetPrices` (Units.cpp) counts them for the market's rents. The count
// walks the city's buildings rather than the index of rooms by kind: a
// review adds rooms as it raises sites (RoomIndex's contract is a city that
// does not change), and this is read while a night's raises are under way.

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>

#include "mechapunk/sim/World.hpp"

namespace mechapunk::sim {

// REQ-130
std::array<std::uint16_t, 4> World::HomeDemand() const {
    std::array<std::int64_t, 4> homes{};
    std::array<std::int64_t, 4> empty{};
    for (const Building& building : state_.city.buildings) {
        for (const Room& apartment : building.rooms) {
            if (apartment.kind != RoomKind::Apartment) {
                continue;
            }
            const std::size_t kind = static_cast<std::size_t>(apartment.apartmentClass);
            if (kind < 2) {
                // `None` and `Dorm`: not homes the market sells.
                continue;
            }
            ++homes.at(kind - 2);
            empty.at(kind - 2) += ResidentsOf(apartment.id) == 0 ? 1 : 0;
        }
    }
    std::array<std::uint16_t, 4> demand{};
    for (std::size_t kind = 0; kind < homes.size(); ++kind) {
        if (homes[kind] == 0) {
            // A class with no homes asks the least: nothing is let in it, so
            // the share is zero and the formula would ask the minimum itself.
            demand[kind] = 10;
            continue;
        }
        // 10 + 90 x the share of the class's homes that are let, rounded: a
        // full class asks 100, an empty one 10. The division is float, so a
        // class of fewer than ten homes does not round to the minimum.
        demand[kind] = static_cast<std::uint16_t>(
            std::lround(10.0 +
                        90.0 * static_cast<double>(homes[kind] - empty[kind]) /
                            static_cast<double>(homes[kind])));
    }
    return demand;
}

}  // namespace mechapunk::sim
