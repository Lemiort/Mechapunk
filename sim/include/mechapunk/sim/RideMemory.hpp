// Remembers what the metro answered. Robots that end a shift together ask for
// the same rides thousands of times a minute, each weighing every venue there
// and back; the answer depends only on the two stations, the minute and the
// timetable. A cache: never saved, and an answer is the same with or without it.
#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

#include "mechapunk/sim/GameTime.hpp"
#include "mechapunk/sim/Metro.hpp"

namespace mechapunk::sim {

// The quickest ride between two stations, as far as an estimate needs it.
struct RideEstimate {
    bool found{false};    // No train may get there before the next day.
    std::uint32_t via{};  // Where it changes lines; the last station if not.
    Tick off{};           // The end of the minute the last train arrives in.

    bool operator==(const RideEstimate&) const = default;
};

// REQ-272
class RideMemory {
public:
    // A fixed number, so it does not grow with the city; a question that finds
    // its place taken by another writes over it.
    static constexpr std::size_t kPlaces = 65536;

    // The quickest ride for a rider on the platform at the start of a minute.
    [[nodiscard]] RideEstimate Ask(const Metro& metro, std::uint32_t fromStation,
                                   std::uint32_t toStation, Tick onPlatform);

    // Where the answer to a question is kept.
    [[nodiscard]] static std::size_t PlaceOf(std::uint32_t fromStation, std::uint32_t toStation,
                                             Tick onPlatform) noexcept;
    // How many questions had to be searched; only the tests ask.
    [[nodiscard]] std::uint64_t Searches() const noexcept { return searches_; }

private:
    struct Place {
        // From a station to itself is never asked, so this is an empty place.
        std::uint32_t from{}, to{};
        Tick onPlatform{};
        RideEstimate answer;
    };

    // The timetable the answers are from. Holding it keeps its address from
    // being given to a later one, which would then pass for it.
    std::shared_ptr<const Timetable> timetable_;
    std::vector<Place> places_;
    std::uint64_t searches_{};
};

}  // namespace mechapunk::sim
