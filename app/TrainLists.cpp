// REQ-343
// See TrainLists.hpp.

#include "TrainLists.hpp"

#include <algorithm>
#include <cstddef>
#include <format>
#include <utility>

#include "LineLists.hpp"
#include "TrainPick.hpp"
#include "mechapunk/sim/GameTime.hpp"
#include "mechapunk/sim/Intercity.hpp"
#include "mechapunk/sim/Timetable.hpp"

namespace mechapunk {
namespace {

// The ride of a route at `time`, or else the next one.
std::vector<sim::RouteStep>::const_iterator RideFrom(const std::vector<sim::RouteStep>& route, double time) {
    return std::ranges::find_if(
        route, [&](const sim::RouteStep& step) { return step.kind == sim::StepKind::Ride && time < step.ends; });
}

// A booking counts the cars from the one ahead as the train leaves with it.
TrainCar CarBooked(const sim::RouteStep& ride, const sim::City& city, const sim::Metro& metro) {
    const std::uint32_t train = metro.TrainOfRun(ride.line, ride.run);
    const std::uint32_t ahead =
        AheadCar(city, metro.TrainAt(ride.line, train, ride.starts + sim::kDwellMinutes));
    return {.line = ride.line, .train = train, .car = ride.car == 0 ? ahead : 1 - ahead};
}

}  // namespace

std::string CarName(const TrainCar& car) {
    if (IsIntercity(car)) {
        return std::format("Intercity train {}, car {}", car.train + 1, car.car + 1);
    }
    return std::format("{}, train {}, car {}", LineName(car.line), car.train + 1, car.car + 1);
}

std::optional<TrainFacts> TrainFactsOf(const sim::City& city, const sim::Metro& metro, const TrainCar& car,
                                       double time) {
    const sim::Timetable& table = *metro.SharedTimetable();
    if (car.line >= metro.Lines().size() || car.line >= table.LineCount() ||
        car.train >= metro.Lines()[car.line].trains || table.StopsOf(car.line).empty()) {
        return std::nullopt;
    }
    using Phase = sim::TrainState::Phase;
    const sim::TrainState state = metro.TrainAt(car.line, car.train, time);
    const std::uint32_t firstStation = table.StationOfStop(car.line, 0);
    TrainFacts facts{.frontCar = AheadCar(city, state)};
    if (state.phase == Phase::InDepot) {
        return facts;
    }
    if (state.phase == Phase::EnteringDepot) {
        facts.doing = TrainDoing::EnteringDepot;
        return facts;
    }
    if (state.phase == Phase::LeavingDepot) {
        facts.doing = TrainDoing::LeavingDepot;
        if (const auto arrives = table.NextStopAt(car.line, car.train, time)) {
            facts.next = NextStop{.station = firstStation, .arrives = *arrives};
        }
        return facts;
    }
    const auto run = table.TrainRunAt(car.line, car.train, time);
    if (!run) {
        // Its day's runs are over: at the first platform a last time.
        facts.doing = TrainDoing::AtStation;
        facts.station = firstStation;
        return facts;
    }
    const auto& stops = table.StopsOf(car.line);
    facts.doing = TrainDoing::Running;
    if (run->standing) {
        const bool platform = stops[*run->standing].platform != sim::kNoPlatform;
        facts.doing = platform ? TrainDoing::AtStation : TrainDoing::Turning;
        if (platform) {
            facts.station = table.StationOfStop(car.line, *run->standing);
        }
    }
    const auto& arrivals = table.RunsOf(car.line).at(run->run).arrives;
    facts.next = NextStop{.station = firstStation, .arrives = run->ends};
    for (std::size_t stop = 0; stop < arrivals.size(); ++stop) {
        if (arrivals[stop] > run->into && stops[stop].platform != sim::kNoPlatform) {
            facts.next = NextStop{.station = table.StationOfStop(car.line, stop),
                                  .arrives = static_cast<double>(run->dayStart) + arrivals[stop]};
            break;
        }
    }
    return facts;
}

std::optional<IntercityFacts> IntercityFactsOf(const sim::IntercityLine& line, const sim::IntercitySettings& settings,
                                               std::uint32_t train, double minuteOfDay) {
    const std::vector<std::uint32_t> arrivals = sim::IntercityArrivals(settings);
    if (train >= arrivals.size()) {
        return std::nullopt;
    }
    IntercityFacts facts{.platform = train % 2,
                         .arrives = arrivals[train],
                         .leaves = arrivals[train] + static_cast<std::uint32_t>(settings.standMinutes)};
    const auto now = sim::IntercityTrainAt(line, settings, minuteOfDay);
    if (!now || now->train != train) {
        facts.doing = minuteOfDay < facts.arrives ? IntercityDoing::Expected : IntercityDoing::Gone;
        return facts;
    }
    using Phase = sim::IntercityTrain::Phase;
    facts.platform = now->platform;
    facts.doing = now->phase == Phase::Arriving   ? IntercityDoing::Arriving
                  : now->phase == Phase::Standing ? IntercityDoing::Standing
                                                  : IntercityDoing::Leaving;
    return facts;
}

std::vector<Rider> NewcomersIn(const std::vector<NewcomerFrame>& expected, const std::vector<RobotFrame>& robots,
                               const TrainCar& car, double time) {
    std::vector<Rider> riders;
    const sim::Tick day = sim::DayNumber(static_cast<sim::Tick>(time));
    for (const NewcomerFrame& newcomer : expected) {
        if (newcomer.day == day && newcomer.train == car.train && newcomer.car == car.car) {
            riders.push_back({.robot = newcomer.id, .place = newcomer.place, .settled = true});
        }
    }
    for (const RobotFrame& robot : robots) {
        if (!robot.route || robot.route->empty()) {
            continue;
        }
        const sim::RouteStep& first = robot.route->front();
        if (first.kind == sim::StepKind::Alight && first.car == car.car && time >= first.starts && time < first.ends) {
            riders.push_back({.robot = robot.id, .place = first.place});
        }
    }
    std::ranges::sort(riders, {}, [](const Rider& rider) { return std::pair{!rider.settled, rider.place}; });
    return riders;
}

std::optional<RiddenCar> RiddenAt(const std::vector<sim::RouteStep>& route, const sim::City& city,
                                  const sim::Metro& metro, double time) {
    const auto ride = RideFrom(route, time);
    if (ride == route.end()) {
        return std::nullopt;
    }
    return RiddenCar{.car = CarBooked(*ride, city, metro), .aboard = time >= ride->starts};
}

std::vector<Rider> RidersOf(const std::vector<RobotFrame>& robots, const sim::City& city, const sim::Metro& metro,
                            const TrainCar& car, double time) {
    std::vector<Rider> riders;
    for (const RobotFrame& robot : robots) {
        if (!robot.route) {
            continue;
        }
        const auto ride = RideFrom(*robot.route, time);
        if (ride != robot.route->end() && time >= ride->starts && ride->line == car.line &&
            CarBooked(*ride, city, metro) == car) {
            riders.push_back({.robot = robot.id,
                              .place = ride->place,
                              .settled = time >= ride->starts + sim::kDwellMinutes &&
                                         time < ride->ends - sim::kDwellMinutes});
        }
    }
    std::ranges::sort(riders, {}, [](const Rider& rider) { return std::pair{!rider.settled, rider.place}; });
    return riders;
}

}  // namespace mechapunk
