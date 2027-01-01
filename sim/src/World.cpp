#include "mechapunk/sim/World.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cstdint>
#include <expected>
#include <format>
#include <functional>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

#include "Names.hpp"
#include "mechapunk/sim/Body.hpp"
#include "mechapunk/sim/Venues.hpp"

#include "TradeRules.hpp"
#include "WorldInternal.hpp"

namespace mechapunk::sim {
namespace {

// Walking pace of 1.25 m/s.

// Floors climbed per minute of stairs or elevator.
constexpr std::uint32_t kFloorsPerMinute = 3;

constexpr NeedEffects kWalking{.charge = -8, .condition = -1, .social = -5,
                               .fun = -3};

constexpr NeedEffects kWorking{.charge = -12, .condition = -2, .social = -4,
                               .fun = -4};

constexpr NeedEffects kVisiting{.charge = -3, .condition = -1, .social = -2,
                                .fun = -1};

// REQ-089
void Apply(Needs& needs, const NeedEffects& effects) {
    const auto add = [](std::int32_t& need, std::int32_t delta) {
        need = std::clamp(need + delta * kPeriodScale, 0, Needs::kMax);
    };
    add(needs.charge, effects.charge);
    add(needs.condition, effects.condition);
    add(needs.social, effects.social);
    add(needs.fun, effects.fun);
}

}  // namespace

World::World(WorldState state)
    : state_(std::move(state)),
      routes_(state_.city),
      rooms_(state_.city),
      metro_(state_.city) {
    IndexEconomy();
    CountResidents();
    elevators_.Rebuild(state_.robots, RulesOf(state_.settings.nav), state_.tick);
    trains_.Rebuild(state_.robots, state_.city, [this](const RouteStep& step) {
        return metro_.ServiceDayOf(step.line, step.run, step.fromStop, step.starts);
    });
    for (const Robot& robot : state_.robots) {
        if (robot.activity == RobotActivity::Visiting) {
            ++reserved_[robot.location.value];
            ++guests_[robot.location.value];
        } else if (robot.activity == RobotActivity::Walking) {
            if (IsGuestTrip(robot, robot.destination)) {
                ++reserved_[robot.destination.value];
            }
        }
    }
    TradeRules(*this).ReadShelves();  // REQ-335
}

std::expected<World, std::string> World::FromState(WorldState state) {
    if (auto valid = ValidateWorldState(state); !valid) {
        return std::unexpected(std::move(valid.error()));
    }
    return World(std::move(state));
}

bool World::IsGuestTrip(const Robot& robot, EntityId destination) const {
    const auto room = rooms_.Find(destination);
    return room && CanVisit(room->room->kind) && destination != robot.workspace &&
           destination != robot.patrol;
}

const Robot* World::FindRobot(EntityId id) const noexcept {
    const auto found =
        std::ranges::lower_bound(state_.robots, id, std::less{}, &Robot::id);
    return found != state_.robots.end() && found->id == id ? &*found
                                                           : nullptr;
}

std::uint32_t World::GuestsIn(EntityId room) const {
    const auto found = guests_.find(room.value);
    return found != guests_.end() ? found->second : 0;
}

std::optional<Walk> World::WalkOf(const Robot& robot) {
    if (robot.activity != RobotActivity::Walking) {
        return std::nullopt;
    }
    return Walk{.from = robot.location,
                .to = robot.destination,
                .departedAt = robot.departedAt,
                .arrivesAt = robot.nextActionAt};
}

void World::Step() {
    ++state_.tick;
    if (state_.tick >= state_.weather.changesAt) {
        state_.weather = NextWeather(state_.weather, state_.seed, state_.tick);
        Emit({.tick = state_.tick,
              .kind = EventKind::WeatherChanged,
              .minutes = static_cast<std::uint32_t>(state_.weather.changesAt -
                                                    state_.tick),
              .change = static_cast<std::int32_t>(state_.weather.rain)});
        LeaveSquareForRain();
    }
    if (MinuteOfDay(state_.tick) == 0) {
        CollectRent();
        AgeRobots();
        ReviewHomes();
        ReviewClerks();
        ReviewJobs();
        SpreadDaysOff();
        ReviewGangs();
        FadeBonds();
    }
    // REQ-089
    if (state_.tick % kNeedPeriod == 0) {
        UpdateNeeds();
    }
    // Talks keep their ten-minute rhythm: only the needs update less often.
    // REQ-090
    if (state_.tick % kSocialPeriod == 0) {
        Socialize();
    }
    // Last, once tonight's new memories have pushed out old ones.
    if (MinuteOfDay(state_.tick) == 0) {
        ForgetDeparted();
        TradeProperty();
        SettleEconomy();
        ReviewBanks();
        // After the settlement: the city raises a building when homes or
        // jobs have run short, and its sites pay supplies and grow
        // (Construction.cpp).
        ReviewStreets();
        ReviewTransit();
        ReviewMetroAuthority();
        TradeRules(*this).ReviewWarehouses();  // REQ-330
        ReviewConstruction();
        TradeRules(*this).Night();  // REQ-322
    }
    // Service has ended and the depot runs have not begun: the one time a
    // line may change its trains without moving a run under a rider.
    if (MinuteOfDay(state_.tick) == kTrainReviewMinute) {
        ReviewTrains();
    }
    TradeRules(*this).Minute();  // REQ-323
    // REQ-309
    AdmitNewcomers();
    // Robots act in id order, so random draws happen in a fixed order.
    for (Robot& robot : state_.robots) {
        if (robot.nextActionAt <= state_.tick) {
            Act(robot);
        }
    }
    PlayMusic();
    // Last of all, for every call of the minute to come is known by now.
    // REQ-355
    const ElevatorRules lifts = RulesOf(state_.settings.nav);
    if (MinuteOfDay(state_.tick) == 0) {
        Elevators::Tidy(state_.lifts, state_.city, lifts);
    }
    elevators_.Run(state_.lifts, state_.robots, state_.city, lifts, state_.tick,
                   [this](Robot& robot, std::size_t step, double planned) { LiftEnded(robot, step, planned); });
}

void World::RunFor(Tick minutes) {
    for (Tick minute = 0; minute < minutes; ++minute) {
        Step();
    }
}

void World::UpdateNeeds() {
    for (Robot& robot : state_.robots) {
        // A damaged torso drains the battery faster while the robot is not
        // charging: only the drain of its activity scales (task L, step L11).
        const std::int64_t drain =
            100 + ((kWholePart - Part(robot.body, BodyPart::Torso).condition) /
                   state_.settings.body.torsoDrainDivisor);
        const auto drained = [&](NeedEffects effects) {
            effects.charge = -static_cast<std::int32_t>(
                (static_cast<std::int64_t>(-effects.charge) * drain + 99) / 100);
            return effects;
        };
        switch (robot.activity) {
            case RobotActivity::Resting:
                Apply(robot.needs, kResting);
                break;
            case RobotActivity::Walking:
                Apply(robot.needs, drained(kWalking));
                break;
            case RobotActivity::Working:
                Apply(robot.needs, drained(kWorking));
                break;
            case RobotActivity::Visiting: {
                Apply(robot.needs, drained(kVisiting));
                const auto venue = rooms_.Find(robot.location);
                if (const VenueRules* rules =
                        venue ? FindVenueRules(venue->room->kind) : nullptr) {
                    const std::uint32_t others =
                        GuestsIn(robot.location) > 0
                            ? GuestsIn(robot.location) - 1
                            : 0;
                    const NeedEffects effects = VisitEffects(venue->room->kind, *rules, others);
                    Apply(robot.needs, robot.unserved
                                           ? UnservedEffects(effects, state_.settings.items.outOfStockPercent)
                                           : effects);
                    // REQ-089
                    if (venue->room->kind == RoomKind::Clinic) {
                        const std::int32_t wearBefore = robot.wear;
                        robot.wear = std::max(robot.wear - static_cast<std::int32_t>(state_.settings.behaviour.clinicWearRepair) * kPeriodScale, 0);
                        // The head and the torso follow the wear the clinic
                        // takes away: a dodgy part that pushed wear to
                        // `kMaxWear` one morning must not leave a destroyed
                        // head behind once the clinic has repaired that wear,
                        // so the robot still dies when and only when its wear
                        // is all used up (task L, step L3a).
                        MendBody(robot, wearBefore - robot.wear);
                    }
                    MendParts(robot, venue->room->kind,
                              static_cast<std::int32_t>(state_.settings.body.mendPerPeriod) * kPeriodScale);
                }
                break;
            }
        }
        // Wear limits how good a robot's condition can get.
        robot.needs.condition =
            std::min(robot.needs.condition, kMaxWear - robot.wear);
    }
}

std::vector<Item> World::ItemsAt(EntityId where) {
    std::vector<Item> items;
    for (const std::uint32_t at : TradeRules(*this).At(where)) {
        items.push_back(state_.items[at]);
    }
    return items;
}

void World::Emit(const SimEvent& event) {
    if (sink_) {
        sink_(event);
    }
    Chronicle(event);
}

}  // namespace mechapunk::sim
