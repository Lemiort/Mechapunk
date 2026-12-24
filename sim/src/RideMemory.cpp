#include "mechapunk/sim/RideMemory.hpp"

#include <cmath>
#include <vector>

namespace mechapunk::sim {

std::size_t RideMemory::PlaceOf(std::uint32_t fromStation, std::uint32_t toStation,
                                Tick onPlatform) noexcept {
    // Neighbouring minutes and stations spread over all places.
    std::uint64_t mixed = (static_cast<std::uint64_t>(fromStation) << 32U) | toStation;
    mixed = (mixed * 0x9E3779B97F4A7C15ULL) ^ (mixed >> 29U);
    mixed = (mixed + static_cast<std::uint64_t>(onPlatform)) * 0xBF58476D1CE4E5B9ULL;
    return static_cast<std::size_t>(mixed >> 48U);
}
static_assert(RideMemory::kPlaces == std::size_t{1} << 16U, "PlaceOf gives sixteen bits");

// REQ-272
RideEstimate RideMemory::Ask(const Metro& metro, std::uint32_t fromStation,
                             std::uint32_t toStation, Tick onPlatform) {
    if (fromStation == toStation) {
        return {};
    }
    if (places_.empty() || timetable_ != metro.SharedTimetable()) {
        timetable_ = metro.SharedTimetable();
        places_.assign(kPlaces, {});
    }
    Place& place = places_[PlaceOf(fromStation, toStation, onPlatform)];
    if (place.from != fromStation || place.to != toStation || place.onPlatform != onPlatform) {
        ++searches_;
        const std::vector<Leg> legs =
            metro.Route(fromStation, toStation, static_cast<double>(onPlatform));
        place = {.from = fromStation, .to = toStation, .onPlatform = onPlatform, .answer = {}};
        if (!legs.empty()) {
            place.answer = {.found = true,
                            .via = legs.front().toStation,
                            .off = static_cast<Tick>(std::ceil(legs.back().arrives))};
        }
    }
    return place.answer;
}

}  // namespace mechapunk::sim
