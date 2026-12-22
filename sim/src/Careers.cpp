// Work and money stories: robots are promoted or fired by how they do at
// work, find new jobs when out of work, move up when they have saved, and
// are evicted when they fall too far behind on rent.
#include "mechapunk/sim/Careers.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <functional>
#include <limits>
#include <optional>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "mechapunk/sim/Construction.hpp"
#include "mechapunk/sim/World.hpp"

namespace mechapunk::sim {

namespace {
constexpr std::int32_t kPromotionStep = 10;

constexpr std::int32_t kFirstPromotion = 15;

constexpr std::uint32_t kRaisePercentPerLevel = 15;

constexpr std::array<std::string_view, kMaxJobLevel + 1> kJobTitles{
    "junior", "regular", "senior", "lead"};
}  // namespace

std::string_view JobTitle(std::uint8_t level) noexcept {
    return kJobTitles.at(std::min<std::size_t>(level, kMaxJobLevel));
}

std::uint32_t WageAtLevel(std::uint32_t baseWage, std::uint8_t level) noexcept {
    return baseWage * (100 + (kRaisePercentPerLevel * level)) / 100;
}

std::int32_t PromotionTarget(std::uint8_t level) noexcept {
    return kFirstPromotion + (kPromotionStep * level);
}

std::uint32_t World::WageOf(const Robot& robot) const {
    return WageAtLevel(ShiftOf(robot).wage, robot.jobLevel);
}

Shift JobShift(const RoomRef& job, EntityId robot) noexcept {
    const StaffRules* staff = FindStaffRules(job.room->kind);
    if (staff == nullptr) {
        return job.building->shift;
    }
    const std::uint32_t slot = ShiftSlot(robot, *staff);
    return {.startMinute = staff->shiftStarts.at(slot),
            .lengthMinutes = staff->lengthMinutes,
            .wage = staff->wage};
}

std::uint64_t JobKey(const Room& job, EntityId robot) noexcept {
    const StaffRules* rules = FindStaffRules(job.kind);
    return (job.id.value * 4) + (rules != nullptr ? ShiftSlot(robot, *rules) : 0);
}

Shift World::ShiftOf(const Robot& robot) const {
    const auto job = rooms_.Find(robot.workspace);
    if (!job) {
        throw std::logic_error("Robot has no job");
    }
    return JobShift(*job, robot.id);
}

std::unordered_map<std::uint64_t, std::uint32_t> World::StaffCounts() const {
    std::unordered_map<std::uint64_t, std::uint32_t> staff;
    for (const Robot& robot : state_.robots) {
        if (const auto job = rooms_.Find(robot.workspace)) {
            ++staff[JobKey(*job->room, robot.id)];
        }
    }
    return staff;
}

std::vector<EntityId> World::OpeningsFor(
    EntityId robot, const std::unordered_map<std::uint64_t, std::uint32_t>& staff) const {
    std::vector<EntityId> openings;
    // A building a project is still raising takes no staff: none of its rooms
    // is an opening until the project is done (task D, step D2c). Its site
    // office is the one exception, and the last loop below asks no skip: that
    // room exists only while the project is going up (step D3d turns it into
    // a vacant unit when the project ends), so it is where the builders work.
    const auto onSite = [this](const RoomRef& place) {
        return IsUnderConstruction(state_.projects, place.building->id);
    };
    const auto taken = [&](const Room& room) {
        const auto found = staff.find(JobKey(room, robot));
        return found != staff.end() ? found->second : 0U;
    };
    for (const RoomRef& workspace : rooms_.RoomsOfKind(RoomKind::Workspace)) {
        if (!onSite(workspace) && taken(*workspace.room) < workspace.room->capacity) {
            openings.push_back(workspace.room->id);
        }
    }
    for (const RoomKind kind : VenueKinds()) {
        for (const RoomRef& venue : rooms_.RoomsOfKind(kind)) {
            if (!onSite(venue) && taken(*venue.room) < StaffPerShift(*venue.room)) {
                openings.push_back(venue.room->id);
            }
        }
    }
    // Police stations and crew rooms: one slot per capacity, checked via JobKey.
    for (const RoomKind kind : std::array{RoomKind::PoliceStation, RoomKind::CrewRoom}) {
        for (const RoomRef& room : rooms_.RoomsOfKind(kind)) {
            if (!onSite(room) && taken(*room.room) < StaffPerShift(*room.room)) {
                openings.push_back(room.room->id);
            }
        }
    }
    // Site offices: the builders' jobs, asked for the same way but without the
    // skip above, since the office is the site's own room and stands only while
    // the project is up.
    for (const RoomRef& office : rooms_.RoomsOfKind(RoomKind::SiteOffice)) {
        if (taken(*office.room) < StaffPerShift(*office.room)) {
            openings.push_back(office.room->id);
        }
    }
    return openings;
}

void World::ScoreArrivalAtWork(Robot& robot) {
    const Needs& needs = robot.needs;
    // An old robot cannot be in better condition than its wear allows; it
    // is worn down only when below half of that, as well as below the bar.
    const std::int32_t reachable = kMaxWear - robot.wear;
    const bool neglected =
        needs.condition < static_cast<std::int32_t>(state_.settings.careers.fitCondition) && needs.condition < reachable / 2;
    if (neglected || needs.charge < static_cast<std::int32_t>(state_.settings.careers.fitCharge)) {
        robot.performance -= static_cast<std::int32_t>(state_.settings.careers.wornDownPenalty);
    }
    // REQ-062
    // A job that needs two hands done with one (task L, step L11).
    if (WorkingHands(robot, state_.settings.body) < ShiftOf(robot).handsNeeded) {
        robot.performance -= static_cast<std::int32_t>(state_.settings.body.missingHandPenalty);
    }
    if (needs.fun < static_cast<std::int32_t>(state_.settings.careers.contentNeed) || needs.social < static_cast<std::int32_t>(state_.settings.careers.contentNeed)) {
        robot.performance -= static_cast<std::int32_t>(state_.settings.careers.miserablePenalty);
    }
}

void World::EndShift(Robot& robot) {
    PutDown(robot, HeldItem::Baton, HeldItem::Tool);
    // A shift wears the hands, the dominant one more (task L, step L5). A lost
    // hand has nothing left to wear.
    const std::int64_t wearPerShift = state_.settings.body.handWearPerShift;
    const std::int64_t dominantShare =
        (wearPerShift * state_.settings.body.dominantHandPercent + 99) / 100;
    const BodyPart otherHand = robot.body.dominantHand == BodyPart::LeftHand
                                   ? BodyPart::RightHand
                                   : BodyPart::LeftHand;
    for (const auto& [hand, wear] :
         {std::pair{robot.body.dominantHand, dominantShare},
          std::pair{otherHand, wearPerShift - dominantShare}}) {
        PartState& part = Part(robot.body, hand);
        if (!part.lost) {
            part.condition = static_cast<std::int32_t>(std::max<std::int64_t>(0, part.condition - wear));
        }
    }
    const auto score =
        static_cast<std::int32_t>(state_.random.UniformInt(0, static_cast<std::uint32_t>(state_.settings.careers.bestShift)));
    robot.performance = std::clamp(robot.performance + score, static_cast<std::int32_t>(state_.settings.careers.firingPerformance),
                                   PromotionTarget(robot.jobLevel));
    if (robot.performance >= PromotionTarget(robot.jobLevel) &&
        robot.jobLevel < kMaxJobLevel) {
        ++robot.jobLevel;
        robot.performance = 0;
        Remember(robot, MemoryKind::Promoted, {}, robot.workspace);
    } else if (robot.performance <= static_cast<std::int32_t>(state_.settings.careers.firingPerformance) &&
               !RunsOwnVenue(robot)) {
        // REQ-249
        // Nobody fires the owner of the venue.
        const EntityId lost = robot.workspace;
        robot.workspace = {};
        robot.jobLevel = 0;
        robot.performance = 0;
        robot.commuteAt = kNoCommute;
        Remember(robot, MemoryKind::LostJob, {}, lost);
    }
}

void World::ReviewJobs() {
    std::unordered_map<std::uint64_t, std::uint32_t> staff = StaffCounts();
    for (Robot& robot : state_.robots) {
        if (robot.workspace.IsValid() ||
            state_.random.UniformInt(1, 100) > static_cast<std::uint32_t>(state_.settings.careers.hirePercent)) {
            continue;
        }
        const std::vector<EntityId> openings = OpeningsFor(robot.id, staff);
        if (openings.empty()) {
            continue;  // Nothing on the shifts it could work.
        }
        EntityId job = openings.at(state_.random.UniformInt(
            0, static_cast<std::uint32_t>(openings.size() - 1)));
        // The trains need drivers: a place in a crew room comes first. The
        // draw above is made all the same, so the random stream does not move.
        if (const auto driver = std::ranges::find_if(openings, [&](EntityId opening) {
                const auto found = rooms_.Find(opening);
                return found && found->room->kind == RoomKind::CrewRoom;
            });
            driver != openings.end()) {
            job = *driver;
        }
        ++staff[JobKey(*rooms_.Find(job)->room, robot.id)];
        robot.workspace = job;
        robot.jobLevel = 0;
        robot.performance = 0;
        Remember(robot, MemoryKind::FoundJob, {}, job);
        if (robot.activity == RobotActivity::Resting) {
            ScheduleNextCommute(robot);
        }
    }
}

}  // namespace mechapunk::sim
