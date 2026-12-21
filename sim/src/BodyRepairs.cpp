// What a robot's body gets at a venue (task L, step L12): the parts a clinic or
// the black market fits, torso surgery at a clinic, and what a repair shop or a
// clinic mends while the robot stays.
#include <algorithm>
#include <cstdint>

#include "mechapunk/sim/Body.hpp"
#include "mechapunk/sim/World.hpp"

namespace mechapunk::sim {

// REQ-065
std::uint32_t World::TendBody(Robot& robot, const Room& venue) {
    const BodySettings& settings = state_.settings.body;
    const bool clinic = venue.kind == RoomKind::Clinic;
    if (!clinic && venue.kind != RoomKind::BlackMarket) {
        return 0;
    }
    const auto means = [&] { return robot.credits + robot.savings; };
    // Payments go through `Sell` like every other (rule 2), out of savings
    // when the pocket is short; a visit's body work is a venue sale.
    const auto pay = [&](std::int64_t price) {
        if (robot.credits < price) {
            Withdraw(robot, price - robot.credits);
        }
        Sell(robot, venue.owner, price);
        robot.spentToday += price;
        state_.today.venueSales += price;
    };
    std::uint32_t minimumStay = 0;
    if (clinic && robot.wear > settings.surgeryWear && means() >= settings.surgeryPrice) {
        pay(settings.surgeryPrice);
        robot.wear = std::max<std::int32_t>(
            0, robot.wear - static_cast<std::int32_t>(settings.surgeryWearRemoved));
        // A new torso is as good as the lasting wear allows; the head, which
        // cannot be exchanged, keeps what it has.
        Part(robot.body, BodyPart::Torso).condition = std::max(0, kMaxWear - robot.wear);
        minimumStay = static_cast<std::uint32_t>(settings.surgeryMinutes);
        ++state_.today.torsoSurgeries;
    }
    const std::int64_t price = clinic ? settings.newPartPrice : settings.usedPartPrice;
    const std::int32_t condition =
        clinic ? kWholePart
               : std::max<std::int32_t>(1, kWholePart - static_cast<std::int32_t>(settings.usedPartWear));
    for (const BodyPart part : {BodyPart::Legs, BodyPart::LeftHand, BodyPart::RightHand}) {
        PartState& state = Part(robot.body, part);
        if (state.lost && means() >= price) {
            pay(price);
            state.lost = false;
            state.condition = condition;
            ++state_.today.partsFitted;
            break;  // One part a visit.
        }
    }
    return minimumStay;
}

}  // namespace mechapunk::sim
