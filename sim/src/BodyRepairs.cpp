// What a robot's body gets at a venue (task L, step L12): torso surgery and new
// parts in a hospital's treatment ward, the part it brings or one of a few at a
// clinic, and a used one to take along at the black market.
#include <algorithm>
#include <cstdint>
#include <optional>

#include "TradeRules.hpp"
#include "mechapunk/sim/Body.hpp"
#include "mechapunk/sim/World.hpp"

namespace mechapunk::sim {

// REQ-065 REQ-369 REQ-370
std::uint32_t World::TendBody(Robot& robot, const Room& venue) {
    const BodySettings& settings = state_.settings.body;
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
    const auto fitted = [&](BodyPart part, std::int32_t condition) {
        Part(robot.body, part) = {.condition = condition, .lost = false};
        ++state_.today.partsFitted;
    };
    // Only what the place has in stock, in the robot's own style, is fitted.
    // REQ-322
    TradeRules trade(*this);
    if (venue.kind == RoomKind::Clinic) {
        const std::optional<BodyPart> part = trade.ClinicPart(venue, robot, means());
        if (!part) {
            return 0;
        }
        if (const std::optional<std::int32_t> brought = trade.FitKept(robot, *part)) {
            fitted(*part, *brought);  // For the fee of the visit.
        } else if (const std::optional<std::int32_t> reserve = trade.FitPart(venue, robot, *part)) {
            pay(settings.reservePartPrice);
            fitted(*part, *reserve);
        }
        return 0;
    }
    if (venue.kind != RoomKind::Ward && venue.kind != RoomKind::BlackMarket) {
        return 0;
    }
    std::uint32_t minimumStay = 0;
    const bool ward = venue.kind == RoomKind::Ward;
    if (ward && robot.wear > settings.surgeryWear && means() >= settings.surgeryPrice &&
        trade.FitPart(venue, robot, BodyPart::Torso)) {
        pay(settings.surgeryPrice);
        robot.wear = std::max<std::int32_t>(
            0, robot.wear - static_cast<std::int32_t>(settings.surgeryWearRemoved));
        // A new torso is as good as the lasting wear allows; the head, which
        // cannot be exchanged, keeps what it has.
        Part(robot.body, BodyPart::Torso).condition = std::max(0, kMaxWear - robot.wear);
        minimumStay = static_cast<std::uint32_t>(settings.surgeryMinutes);
        ++state_.today.torsoSurgeries;
    }
    const std::int64_t price = ward ? settings.newPartPrice : settings.usedPartPrice;
    for (const BodyPart part : kLimbs) {
        // One used part of a kind is enough to carry.
        if (!Part(robot.body, part).lost || (!ward && trade.Keeps(robot, part)) || means() < price) {
            continue;
        }
        if (!ward) {
            if (trade.BuyPart(venue, robot, part)) {
                pay(price);
                break;
            }
        } else if (const std::optional<std::int32_t> condition = trade.FitPart(venue, robot, part)) {
            pay(price);
            fitted(part, *condition);
            break;  // One part a visit.
        }
    }
    return minimumStay;
}

}  // namespace mechapunk::sim
