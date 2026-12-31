// The jobs open to a robot out of work, and the lists of them one night's
// review of jobs shares among the robots looking.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <unordered_map>
#include <utility>
#include <vector>

#include "mechapunk/sim/City.hpp"
#include "mechapunk/sim/Ids.hpp"
#include "mechapunk/sim/World.hpp"

namespace mechapunk::sim {

// Robots holding each job, by JobKey.
using StaffOfJobs = std::unordered_map<std::uint64_t, std::uint32_t>;

// Rooms the goods of a whole town go through: customs and courier depots. With
// fewer than two robots they are shut on somebody's days off.
// REQ-323, REQ-325
inline constexpr std::uint32_t kStaffForEveryDay = 2;
[[nodiscard]] constexpr bool OpensEveryDay(RoomKind kind) noexcept {
    return kind == RoomKind::Customs || kind == RoomKind::CourierDepot;
}

struct OpenJobs {
    std::vector<EntityId> jobs;
    // The one among them that cannot wait, if any, and comes before whatever a
    // robot draws: the first crew room, for the trains need drivers, or else a
    // courier depot or customs that cannot be open every day (REQ-323, REQ-325).
    EntityId urgent;
};

// Jobs a robot could take now: workspaces with room, venues short of staff
// on the shift it would work, and the site office of a building going up,
// whose other rooms open only when the project is done (task D, steps D2c
// and D3c).
[[nodiscard]] OpenJobs FindOpenJobs(const WorldState& state, const RoomIndex& rooms,
                                    EntityId robot, const StaffOfJobs& staff);

// One list of open jobs for all robots that would work the same shifts, made
// when the first of them asks and thrown away when a job fills.
// REQ-274
class Openings {
public:
    // A robot works the same shift wherever shifts divide this number, so its
    // rest from it says which list it reads. No kind of job may have a number
    // of shifts that does not: a test holds that.
    static constexpr std::uint32_t kSlots = 12;

    // Both must outlive it, and no room or project may change meanwhile.
    Openings(const WorldState& state, const RoomIndex& rooms, StaffOfJobs staff)
        : state_(&state), rooms_(&rooms), staff_(std::move(staff)) {}

    // Good until the next `Hire`.
    [[nodiscard]] const OpenJobs& For(EntityId robot);
    void Hire(EntityId robot, EntityId job);
    // How many lists were made; only the tests ask.
    [[nodiscard]] std::uint32_t Made() const noexcept { return made_; }

private:
    struct List {
        bool known{false};
        OpenJobs open;
    };

    const WorldState* state_;
    const RoomIndex* rooms_;
    StaffOfJobs staff_;
    std::array<List, kSlots> lists_;
    std::uint32_t made_{};
};

}  // namespace mechapunk::sim
