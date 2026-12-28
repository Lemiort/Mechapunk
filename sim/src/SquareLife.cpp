// REQ-311
// Life on the central square: what a visit gives, in dry weather and in rain,
// and how its visitors leave when rain begins.

#include <algorithm>
#include <cstdint>

#include "mechapunk/sim/City.hpp"
#include "mechapunk/sim/Venues.hpp"
#include "mechapunk/sim/Weather.hpp"
#include "mechapunk/sim/World.hpp"

namespace mechapunk::sim {

namespace {

// Not all in the same minute.
constexpr std::uint64_t kLeavingMinutes = 5;

}  // namespace

NeedEffects World::VisitEffects(RoomKind kind, const VenueRules& rules, std::uint32_t others) const {
    NeedEffects effects = rules.effects;
    effects.social += std::min(static_cast<std::int32_t>(others) * rules.socialPerGuest, rules.socialGuestCap);
    if (kind == RoomKind::Square && state_.weather.rain > 0) {
        const auto rain = static_cast<std::int64_t>(state_.weather.rain);
        const std::int64_t percent = 100 - ((100 - state_.settings.square.rainPercent) * rain / static_cast<std::int64_t>(kMaxRain));
        effects.social = static_cast<std::int32_t>(effects.social * percent / 100);
        effects.fun = static_cast<std::int32_t>(effects.fun * percent / 100);
    }
    return effects;
}

void World::LeaveSquareForRain() {
    const Building* square = state_.city.centre ? state_.city.FindBuilding(state_.city.centre->square) : nullptr;
    if (square == nullptr || state_.weather.rain == 0) {
        return;
    }
    const EntityId place = square->rooms.front().id;
    for (Robot& robot : state_.robots) {
        if (robot.activity == RobotActivity::Visiting && robot.location == place) {
            robot.nextActionAt = std::min(robot.nextActionAt, state_.tick + (robot.id.value % kLeavingMinutes));
        }
    }
}

}  // namespace mechapunk::sim
