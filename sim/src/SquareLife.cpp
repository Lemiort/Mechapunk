// REQ-311
// Life on the central square: what a visit gives, in dry weather and in rain,
// how its visitors leave when rain begins, and the music of an evening
// (REQ-312).

#include <algorithm>
#include <cstdint>
#include <vector>

#include "mechapunk/sim/City.hpp"
#include "mechapunk/sim/Venues.hpp"
#include "mechapunk/sim/Weather.hpp"
#include "mechapunk/sim/World.hpp"

namespace mechapunk::sim {

namespace {

// Not all in the same minute.
constexpr std::uint64_t kLeavingMinutes = 5;
// How often a visitor may begin to play, and the least it stays to do so.
constexpr Tick kMusicPeriod = 10;

}  // namespace

NeedEffects World::VisitEffects(RoomKind kind, const VenueRules& rules, std::uint32_t others) const {
    NeedEffects effects = rules.effects;
    effects.social += std::min(static_cast<std::int32_t>(others) * rules.socialPerGuest, rules.socialGuestCap);
    if (kind == RoomKind::Square && state_.performance) {
        effects.fun += static_cast<std::int32_t>(FindVenueRules(RoomKind::Cinema)->effects.fun * state_.settings.square.musicFunPercent / 100);
    }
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
    // Nobody plays in the rain.
    state_.performance.reset();
    const EntityId place = square->rooms.front().id;
    for (Robot& robot : state_.robots) {
        if (robot.activity == RobotActivity::Visiting && robot.location == place) {
            robot.nextActionAt = std::min(robot.nextActionAt, state_.tick + (robot.id.value % kLeavingMinutes));
        }
    }
}

void World::PlayMusic() {
    if (!state_.city.centre) {
        return;
    }
    const EntityId place = state_.city.FindBuilding(state_.city.centre->square)->rooms.front().id;
    if (state_.performance) {
        const Robot* performer = MutableRobot(state_.performance->performer);
        if (state_.tick >= state_.performance->endsAt || performer == nullptr ||
            performer->activity != RobotActivity::Visiting || performer->location != place) {
            state_.performance.reset();
        }
        return;
    }
    const SquareSettings& rules = state_.settings.square;
    const auto minute = static_cast<std::int64_t>(MinuteOfDay(state_.tick));
    if (state_.tick % kMusicPeriod != 0 || minute < rules.performFromMinute || minute >= rules.performToMinute ||
        state_.weather.rain > 0 || rules.performStartPercent == 0) {
        return;
    }
    // Those who like synth music come first; without any, everybody who stays.
    std::vector<const Robot*> players;
    bool fans = false;
    for (const Robot& robot : state_.robots) {
        if (robot.activity != RobotActivity::Visiting || robot.location != place ||
            robot.nextActionAt < state_.tick + kMusicPeriod) {
            continue;
        }
        const bool fan = ((static_cast<unsigned>(robot.interests) >> static_cast<unsigned>(Interest::SynthMusic)) & 1U) != 0U;
        if (fan && !fans) {
            players.clear();
            fans = true;
        }
        if (fan == fans) {
            players.push_back(&robot);
        }
    }
    if (players.empty() || static_cast<std::int64_t>(state_.random.UniformInt(1, 100)) > rules.performStartPercent) {
        return;
    }
    const Robot& performer = *players[state_.random.UniformInt(0, static_cast<std::uint32_t>(players.size()) - 1)];
    // It plays until it is tired of it, has to go, or the evening is over.
    const Tick evening = state_.tick + static_cast<Tick>(rules.performToMinute - minute);
    state_.performance = Performance{
        .performer = performer.id,
        .startedAt = state_.tick,
        .endsAt = std::min({state_.tick + static_cast<Tick>(rules.performMinutes), performer.nextActionAt, evening})};
}

void World::TipPerformer(Robot& listener) {
    if (!state_.performance || state_.performance->performer == listener.id ||
        listener.location != state_.city.FindBuilding(state_.city.centre->square)->rooms.front().id) {
        return;
    }
    const SquareSettings& rules = state_.settings.square;
    const std::int64_t most = std::min({rules.maxTip, listener.credits, BudgetOf(listener) - listener.spentToday});
    if (most <= 0 || static_cast<std::int64_t>(state_.random.UniformInt(1, 100)) > rules.tipPercent) {
        return;
    }
    const std::int64_t tip = static_cast<std::int64_t>(state_.random.UniformInt(1, static_cast<std::uint32_t>(most)));
    Pay(listener.id, state_.performance->performer, tip);
    listener.spentToday += tip;
    state_.performance->tips += tip;
}

}  // namespace mechapunk::sim
