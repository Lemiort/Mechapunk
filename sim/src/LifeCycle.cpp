// Robots age and wear out. Clinics undo some of the wear, and the head and
// the torso follow it both ways (task L, step L3a); a robot whose head or
// torso is destroyed is scrapped, its friends remember losing it, and a
// newcomer is chosen to take its place (Newcomers.cpp).
#include <algorithm>
#include <limits>
#include <bit>
#include <cstdint>
#include <functional>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "Openings.hpp"
#include "mechapunk/sim/Body.hpp"
#include "mechapunk/sim/Construction.hpp"
#include "mechapunk/sim/Wardrobe.hpp"
#include "mechapunk/sim/World.hpp"

namespace mechapunk::sim {

namespace {
constexpr std::uint32_t kDaysPerExtraWear = 300;

// Wear added every night: a base amount, more with age, more for a robot
// left run down.
constexpr std::int32_t kBaseWearPerDay = 2;

// The two basic parts decide whether the robot is still there: the head is the
// robot itself and the torso the power it carries, so a robot with no condition
// left in either of them is scrapped, while a hand or the legs at 0 only takes
// something away from what it can do (decision 1 and 2 of task L; a lost limb
// is replaced in step L12). Step L3a pinned the head and the torso to `wear`
// in both directions, so this picks the same robots on the same night as the
// wear number did, which is why the headless log stays byte-identical here.
bool Destroyed(const Robot& robot) noexcept {
    return Part(robot.body, BodyPart::Head).condition == 0 ||
           Part(robot.body, BodyPart::Torso).condition == 0;
}

}  // namespace

std::int32_t WearAtAge(std::uint32_t days) noexcept {
    // The nightly wear summed over a life of `days`.
    const auto age = static_cast<std::int64_t>(days);
    const std::int64_t wear =
        (kBaseWearPerDay * age) +
        ((age * age) / (2 * static_cast<std::int64_t>(kDaysPerExtraWear)));
    return static_cast<std::int32_t>(std::min<std::int64_t>(wear, kMaxWear));
}

std::string_view World::NameOf(EntityId robot) const {
    if (const Robot* living = FindRobot(robot)) {
        return living->name;
    }
    const auto found = std::ranges::lower_bound(state_.departed, robot,
                                                std::less{}, &DepartedRobot::id);
    if (found != state_.departed.end() && found->id == robot) {
        return found->name;
    }
    return "unknown robot";
}

void World::AgeRobots() {
    std::vector<EntityId> wornOut;
    for (Robot& robot : state_.robots) {
        ++robot.age;
        std::int32_t wear =
            kBaseWearPerDay + static_cast<std::int32_t>(robot.age / kDaysPerExtraWear);
        if (robot.needs.condition < static_cast<std::int32_t>(state_.settings.population.neglectedCondition)) {
            wear += static_cast<std::int32_t>(state_.settings.population.neglectWear);
        }
        robot.wear = std::min(robot.wear + wear, kMaxWear);
        // The head and the torso follow the wear the night brings: they are
        // never in better condition than the damage allows, which is what lets
        // step L3b scrap on the parts instead of on the wear number and still
        // pick the same robot on the same night (task L, step L3a).
        CapBody(robot);
        robot.needs.condition = std::min(robot.needs.condition, kMaxWear - robot.wear);
        if (Destroyed(robot)) {
            wornOut.push_back(robot.id);
        }
    }
    // REQ-058
    for (const EntityId id : wornOut) {
        Scrap(id);
    }
    for (std::size_t newcomer = 0; newcomer < wornOut.size(); ++newcomer) {
        ExpectNewcomer();
    }
    // REQ-049
    // Immigrants come on top of the replacements, while there is room.
    if (state_.settings.population.immigration != 0) {
        for (std::int64_t arrived = 0;
             arrived < state_.settings.population.immigrantsPerNight && RoomForNewcomer();
             ++arrived) {
            ExpectNewcomer();
        }
    }
    // REQ-309
    SeatNewcomers(state_, DayNumber(state_.tick));
    ++populationVersion_;
}

bool World::FreeDormBed() const {
    const std::unordered_set<std::uint64_t> homes = HomesTaken(state_);
    return std::ranges::any_of(
        rooms_.RoomsOfKind(RoomKind::Apartment), [&](const RoomRef& apartment) {
            return apartment.room->apartmentClass == ApartmentClass::Dorm &&
                   !homes.contains(apartment.room->id.value) &&
                   !IsUnderConstruction(state_.projects, apartment.building->id);
        });
}

bool World::RoomForNewcomer() const {
    // A job as the next robot would be offered it: ids only grow.
    return FreeDormBed() && !FindOpenJobs(state_, rooms_, EntityId{state_.ids.next}, StaffCounts()).jobs.empty();
}

void World::Scrap(EntityId id) {
    const auto found =
        std::ranges::lower_bound(state_.robots, id, std::less{}, &Robot::id);
    if (found == state_.robots.end() || found->id != id) {
        return;
    }
    Robot& robot = *found;
    // Free its place at a venue, or the one it was heading to.
    if (robot.activity == RobotActivity::Visiting) {
        --reserved_[robot.location.value];
        --guests_[robot.location.value];
    } else if (robot.activity == RobotActivity::Walking) {
        if (IsGuestTrip(robot, robot.destination)) {
            --reserved_[robot.destination.value];
        }
        ReleaseRoute(robot.route);
    }
    // REQ-312
    if (state_.performance && state_.performance->performer == id) {
        state_.performance.reset();
    }
    Emit({.tick = state_.tick,
          .kind = EventKind::Scrapped,
          .robot = robot.id,
          .room = robot.apartment});
    ++state_.today.scrapped;
    Bequeath(robot);
    UndressRobot(state_, id);  // REQ-279
    const auto departed = std::ranges::lower_bound(
        state_.departed, id, std::less{}, &DepartedRobot::id);
    state_.departed.insert(
        departed, {.id = robot.id, .name = robot.name, .scrappedAt = state_.tick});
    state_.robots.erase(found);
    ++populationVersion_;
    CountResidents();

    // Friends remember; everyone forgets the bond.
    for (Robot& other : state_.robots) {
        const auto bond =
            std::ranges::find(other.bonds, id, &Bond::robot);
        if (bond == other.bonds.end()) {
            continue;
        }
        const bool friends = bond->level == BondLevel::Friend ||
                             bond->level == BondLevel::CloseFriend;
        other.bonds.erase(bond);
        if (friends) {
            Remember(other, MemoryKind::LostFriend, id, {});
        }
    }
}

void World::ForgetDeparted() {
    // Keep a scrapped robot's name only while someone still remembers it.
    std::unordered_set<std::uint64_t> remembered;
    for (const Robot& robot : state_.robots) {
        for (const Memory& memory : robot.memories) {
            remembered.insert(memory.robot.value);
        }
    }
    if (std::erase_if(state_.departed, [&](const DepartedRobot& departed) {
            return !remembered.contains(departed.id.value);
        }) > 0) {
        ++populationVersion_;
    }
}

}  // namespace mechapunk::sim
