#include "RoomSpots.hpp"

#include <algorithm>
#include <cstddef>
#include <functional>
#include <unordered_set>

#include "SquareSpots.hpp"

namespace mechapunk {

std::optional<std::size_t> RoomSpots::Find(std::uint64_t robot, sim::EntityId room) const {
    for (const auto* spots : {&leaving, &taken}) {
        if (const auto found = spots->find(robot); found != spots->end() && found->second.room == room) {
            return found->second.spot;
        }
    }
    return std::nullopt;
}

std::pair<std::size_t, std::size_t> SpotRange(std::size_t count,
                                                        std::size_t staffSpots, bool staff) {
    if (staffSpots == 0 || staffSpots >= count) {
        return {0, count};
    }
    return staff ? std::pair{count - staffSpots, count}
                 : std::pair{std::size_t{0}, count - staffSpots};
}

std::vector<const RobotFrame*> RobotsNear(std::span<const RobotFrame> robots,
                                          const std::vector<const RoomPlan*>& rooms, const RoomSpots& before) {
    std::vector<sim::EntityId> shown;
    for (const RoomPlan* room : rooms) {
        shown.push_back(room->room);
    }
    // Also rooms that are no longer shown: who walks out of one keeps its spot.
    for (const auto* spots : {&before.leaving, &before.taken}) {
        for (const auto& [robot, spot] : *spots) {
            if (std::ranges::find(shown, spot.room) == shown.end()) {
                shown.push_back(spot.room);
            }
        }
    }
    std::vector<const RobotFrame*> near;
    for (const RobotFrame& robot : robots) {
        if (std::ranges::any_of(shown, [&](sim::EntityId room) {
                return room == robot.location || room == robot.destination;
            })) {
            near.push_back(&robot);
        }
    }
    return near;
}

RoomSpots AssignRoomSpots(std::span<const RobotFrame* const> robots, const std::vector<const RoomPlan*>& rooms,
                          sim::EntityId square, const RoomSpots& before) {
    // Robots in a room or heading to it, earliest arrival first.
    std::unordered_map<std::uint64_t, std::vector<std::pair<sim::Tick, std::uint64_t>>>
        visitors;
    std::unordered_map<std::uint64_t, std::size_t> spotCounts;
    std::unordered_map<std::uint64_t, std::size_t> staffCounts;
    std::unordered_map<std::uint64_t, std::size_t> sought;
    for (const RoomPlan* room : rooms) {
        if (!room->home && !room->spots.empty()) {
            visitors[room->room.value];
            spotCounts[room->room.value] = room->spots.size();
            staffCounts[room->room.value] = room->staffSpots;
            sought[room->room.value] = room->sought;
        }
    }
    // Robots at, or on their way to, the venue they work at.
    std::unordered_set<std::uint64_t> staff;
    for (const RobotFrame* at : robots) {
        const RobotFrame& robot = *at;
        if (robot.workspace.IsValid() && visitors.contains(robot.workspace.value) &&
            (robot.workspace == robot.location || robot.workspace == robot.destination)) {
            staff.insert(robot.id.value);
        }
    }
    RoomSpots next;
    for (const RobotFrame* at : robots) {
        const RobotFrame& robot = *at;
        const bool walking = robot.activity == sim::RobotActivity::Walking;
        const sim::EntityId room = walking ? robot.destination : robot.location;
        if (const auto found = visitors.find(room.value); found != visitors.end()) {
            found->second.emplace_back(robot.arrivesAt, robot.id.value);
        }
        // A robot on its way out keeps the spot it left from.
        if (walking) {
            if (const auto kept = before.Find(robot.id.value, robot.location)) {
                next.leaving[robot.id.value] = {.room = robot.location, .spot = *kept};
            }
        }
    }
    for (auto& [roomValue, guests] : visitors) {
        std::ranges::sort(guests);
        const std::size_t count = spotCounts.at(roomValue);
        const sim::EntityId room{roomValue};
        std::vector<bool> taken(count, false);
        std::vector<std::uint64_t> newcomers;
        const std::size_t staffSpots = staffCounts.at(roomValue);
        // Robots keep the spots they already had.
        for (const auto& [arrives, id] : guests) {
            const auto had = before.Find(id, room);
            const auto [first, last] = SpotRange(count, staffSpots, staff.contains(id));
            if (had && *had >= first && *had < last && !taken[*had]) {
                taken[*had] = true;
                next.taken[id] = {.room = room, .spot = *had};
            } else {
                newcomers.push_back(id);
            }
        }
        // On the square they look for company (REQ-311).
        if (room == square) {
            for (const std::uint64_t id : newcomers) {
                const std::size_t spot = PickSquareSpot(id, taken);
                taken[spot] = true;
                next.taken[id] = {.room = room, .spot = spot};
            }
            continue;
        }
        // Newcomers take their favourite free spot, or the next free one.
        for (const std::uint64_t id : newcomers) {
            auto [first, last] = SpotRange(count, staffSpots, staff.contains(id));
            // REQ-347
            const std::size_t best = std::min(first + sought.at(roomValue), last);
            if (!staff.contains(id) && std::any_of(taken.begin() + static_cast<std::ptrdiff_t>(first), taken.begin() + static_cast<std::ptrdiff_t>(best), std::logical_not{})) {
                last = best;
            }
            const std::size_t range = last - first;
            const std::size_t favourite =
                static_cast<std::size_t>((id * 2654435761ULL) >> 11U) % range;
            std::size_t spot = first + favourite;
            for (std::size_t step = 0; step < range; ++step) {
                const std::size_t candidate = first + ((favourite + step) % range);
                if (!taken[candidate]) {
                    spot = candidate;
                    break;
                }
            }
            if (spot < count) {
                taken[spot] = true;
            }
            next.taken[id] = {.room = room, .spot = spot};
        }
    }
    return next;
}

}  // namespace mechapunk
