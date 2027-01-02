#pragma once

// A robot as it is saved: who it is, where it lives and works, what it is
// doing, needs and owns, and the trip it is on.

#include <cstdint>
#include <string>
#include <vector>

#include "mechapunk/sim/Body.hpp"
#include "mechapunk/sim/GameTime.hpp"
#include "mechapunk/sim/Ids.hpp"
#include "mechapunk/sim/Items.hpp"
#include "mechapunk/sim/Route.hpp"
#include "mechapunk/sim/Social.hpp"
#include "mechapunk/sim/Venues.hpp"

namespace mechapunk::sim {

enum class RobotActivity : std::uint8_t {
    Resting,   // In its apartment.
    Walking,   // On the way from `location` to `destination`.
    Working,   // In its workspace.
    Visiting,  // In a venue.
};

// Lasting damage at which a robot is scrapped. A robot's condition can
// never be better than kMaxWear minus its wear.
// REQ-091
inline constexpr std::int32_t kMaxWear = 1000;

// The wear a robot has gathered by `days` old, never fixed.
[[nodiscard]] std::int32_t WearAtAge(std::uint32_t days) noexcept;

struct Robot {
    EntityId id;
    std::string name;
    EntityId apartment;  // Room the robot lives in.
    EntityId workspace;  // Room the robot works in; none while out of work.
    RobotActivity activity{RobotActivity::Resting};
    // Room the robot is in, or has just left while walking.
    EntityId location;
    // Room the robot is walking to; none unless walking.
    EntityId destination;
    // Venue an officer is patrolling, none at the station; for a courier the
    // room it walks to or is in on the clock (REQ-325).
    EntityId patrol;
    // The place it visits had nothing left to serve it (REQ-322).
    bool unserved{false};
    Tick departedAt{};
    // Tick of the next scheduled change: leaving, arriving, ending a shift
    // or ending a visit.
    Tick nextActionAt{};
    // Start of the shift the robot is heading to, working, or last worked.
    Tick shiftStartsAt{};
    // Personal habit: minutes the robot aims to arrive before its shift.
    std::uint32_t punctualityMinutes{};
    // Bit d set: no shift starts on day of the week d (0 = Monday).
    std::uint8_t daysOff{};
    // When the robot leaves home for its next shift; planned on getting home.
    Tick commuteAt{};
    Needs needs;
    std::int64_t credits{};
    // Rent, or for an apartment it owns the upkeep, not yet paid; collected
    // from later credits first.
    std::int64_t rentOwed{};
    // The bank it saves at and borrows from, and what it has saved there:
    // credits the bank holds and owes it.
    EntityId bank;
    std::int64_t savings{};
    // Spent on outings since midnight, against its daily budget.
    std::int64_t spentToday{};
    // Bit n set: likes Interest n.
    std::uint8_t interests{};
    // Robots it has talked to, sorted by their id.
    std::vector<Bond> bonds;
    // Moments it remembers, oldest first.
    std::vector<Memory> memories;
    // 0 (junior) to kMaxJobLevel (lead); higher levels earn more.
    std::uint8_t jobLevel{};
    // How the robot has done at work since it was hired or last promoted.
    std::int32_t performance{};
    // Days since the robot was built.
    std::uint32_t age{};
    // Lasting damage from 0 to kMaxWear; hospitals take some of it away.
    std::int32_t wear{};
    // Its five body parts (Body.hpp): head, torso, hands and legs, new when
    // the robot is built, and capped by its wear there (step L3 caps it again
    // wherever wear grows).
    Body body;
    // What the robot holds, at most one item per hand (task L, step L9).
    std::vector<HeldItem> held;
    // Which gang the robot belongs to, none if zero; arrests for robbing.
    EntityId gang;
    std::uint32_t arrests{};
    // The trip under way, as the steps the simulation planned for it (task O,
    // step O3a): out of its room and down its building's stairs, along the
    // streets, up the station's stairs, a wait on the platform, one step per
    // ride and per change of line, then on into the room it is going to. Planned
    // by `PlanRoute` when the robot sets off, and empty whenever the robot is
    // not walking; the last step ends at the minute `nextActionAt` names. The
    // metro part of a walk is read back from these steps with `RideOf`
    // (Route.hpp) - step O3d retired the separate copy of the ride the
    // view, the statistics and the inspector used to keep, so the steps are
    // the one thing that says where a robot is on its way.
    std::vector<RouteStep> route;
};

}  // namespace mechapunk::sim
