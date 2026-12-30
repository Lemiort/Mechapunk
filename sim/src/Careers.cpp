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

#include "Openings.hpp"
#include "TradeRules.hpp"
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
    // REQ-309
    for (const Newcomer& newcomer : state_.expected) {
        if (const auto job = rooms_.Find(newcomer.robot.workspace)) {
            ++staff[JobKey(*job->room, newcomer.robot.id)];
        }
    }
    return staff;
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
    TradeRules(*this).WearTool(robot);  // REQ-322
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
    // REQ-274
    Openings openings(state_, rooms_, StaffCounts());
    for (Robot& robot : state_.robots) {
        if (robot.workspace.IsValid() ||
            state_.random.UniformInt(1, 100) > static_cast<std::uint32_t>(state_.settings.careers.hirePercent)) {
            continue;
        }
        const OpenJobs& open = openings.For(robot.id);
        if (open.jobs.empty()) {
            continue;  // Nothing on the shifts it could work.
        }
        // The draw is made even when a crew room comes first, so the random
        // stream does not move.
        const EntityId drawn = open.jobs.at(
            state_.random.UniformInt(0, static_cast<std::uint32_t>(open.jobs.size() - 1)));
        const EntityId job = open.crewRoom.IsValid() ? open.crewRoom : drawn;
        openings.Hire(robot.id, job);
        if (robot.activity == RobotActivity::Walking && robot.destination == job && IsGuestTrip(robot, job)) {
            --reserved_[job.value];  // It arrives there as staff: a guest's place is free again.
        }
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
