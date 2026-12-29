#pragma once

// Who takes which spot in the rooms being shown: the open floor's and the
// central square's. Pure data in, pure data out, so the tests can follow a
// robot from room to room without a renderer.

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <unordered_map>
#include <utility>
#include <vector>

#include "Interior.hpp"
#include "SimulationHost.hpp"
#include "mechapunk/sim/Ids.hpp"

namespace mechapunk {

struct RoomSpots {
    struct Taken {
        sim::EntityId room;
        std::size_t spot{};
    };
    // By robot: the spot it has, or walks to; and the spot it is walking away
    // from. A robot between two shown rooms has one of each.
    std::unordered_map<std::uint64_t, Taken> taken;
    std::unordered_map<std::uint64_t, Taken> leaving;

    [[nodiscard]] std::optional<std::size_t> Find(std::uint64_t robot, sim::EntityId room) const;
};

// The spots, first to last (exclusive), for staff or for guests.
[[nodiscard]] std::pair<std::size_t, std::size_t> SpotRange(std::size_t count, std::size_t staffSpots,
                                                            bool staff);

// The robots `AssignRoomSpots` has to look at, in the order of `robots`: those in
// a room of `rooms`, on their way there, or leaving one they had a spot in. Few
// of a city's, so it is one quick pass over them all for every picture.
// REQ-316
[[nodiscard]] std::vector<const RobotFrame*> RobotsNear(std::span<const RobotFrame> robots,
                                                        const std::vector<const RoomPlan*>& rooms,
                                                        const RoomSpots& before);

// Gives the robots in or walking to `rooms` a spot each, in order of arrival,
// so nobody shares one while another is free. A robot keeps the spot it had in
// `before` while it stays, and while it walks away from it. On the `square`
// newcomers look for company.
// REQ-311
[[nodiscard]] RoomSpots AssignRoomSpots(std::span<const RobotFrame* const> robots,
                                        const std::vector<const RoomPlan*>& rooms, sim::EntityId square,
                                        const RoomSpots& before);

}  // namespace mechapunk
