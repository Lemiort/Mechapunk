#include "RoomSpots.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <unordered_set>

#include "SquareSpots.hpp"

namespace mechapunk {

namespace {

// The free spot of [from, to) at or after the robot's favourite, going round.
std::optional<std::size_t> FreeSpot(const std::vector<bool>& taken, std::size_t from, std::size_t to,
                                    std::size_t favourite) {
    for (std::size_t step = 0; from < to && step < to - from; ++step) {
        const std::size_t candidate = from + ((favourite + step) % (to - from));
        if (!taken[candidate]) {
            return candidate;
        }
    }
    return std::nullopt;
}

}  // namespace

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
    std::unordered_set<std::uint64_t> workplaces;
    std::unordered_map<std::uint64_t, const RoomPlan*> plans;
    for (const RoomPlan* room : rooms) {
        if (!room->home && !room->spots.empty()) {
            visitors[room->room.value];
            plans[room->room.value] = room;
            spotCounts[room->room.value] = room->spots.size();
            staffCounts[room->room.value] = room->staffSpots;
            sought[room->room.value] = room->sought;
            if (room->workplace) {
                workplaces.insert(room->room.value);
            }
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
            if (had && *had < count && !taken[*had]) {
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
            const bool works = staff.contains(id);
            const auto [first, last] = SpotRange(count, staffSpots, works);
            // Their own places first; when those are full, whatever is free:
            // at a shop's shelves guests before staff, at the machines and
            // desks of a workplace its workers before couriers.
            // REQ-347 REQ-358
            const std::size_t counter = staffSpots < count ? count - staffSpots : count;
            const std::size_t best = std::min(sought.at(roomValue), counter);
            const std::pair bestSpots{std::size_t{0}, best};
            const std::pair others{best, counter};
            const bool itsBest = works == workplaces.contains(roomValue);
            const std::array ranges{works ? std::pair{counter, count} : std::pair{count, count},
                                    itsBest ? bestSpots : others, itsBest ? others : bestSpots,
                                    std::pair{counter, count}};
            const std::size_t favourite = static_cast<std::size_t>((id * 2654435761ULL) >> 11U);
            std::size_t spot = first + (favourite % (last - first));
            // Who works here never lies down: a bed is a guest's. REQ-361
            std::vector<bool> closed = taken;
            if (works) {
                const std::vector<Spot>& places = plans.at(roomValue)->spots;
                for (std::size_t at = 0; at < count; ++at) {
                    if (places[at].pose == Pose::Lying) {
                        closed[at] = true;
                    }
                }
                // With every other place taken, it shares one it may stand at.
                for (std::size_t step = 0; step < count && places[spot].pose == Pose::Lying; ++step) {
                    spot = (spot + 1) % count;
                }
            }
            for (const auto& [from, to] : ranges) {
                if (const auto free = FreeSpot(closed, from, to, favourite)) {
                    spot = *free;
                    break;
                }
            }
            taken[spot] = true;
            next.taken[id] = {.room = room, .spot = spot};
        }
    }
    return next;
}

}  // namespace mechapunk
