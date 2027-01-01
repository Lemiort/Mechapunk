// Elevators that come when they are called: how many cars a building has, which
// car takes a call, and where the cars go minute by minute.
#include "mechapunk/sim/Elevators.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstdlib>
#include <limits>
#include <optional>

#include "mechapunk/sim/Robot.hpp"
#include "mechapunk/sim/Settings.hpp"

namespace mechapunk::sim {

namespace {

constexpr std::uint32_t kNoCar = std::numeric_limits<std::uint32_t>::max();

double MoveMinutes(const ElevatorRules& rules) {
    return 1.0 / static_cast<double>(std::max<std::uint32_t>(1, rules.floorsPerMinute));
}

double StopMinutes(const ElevatorRules& rules) {
    return static_cast<double>(rules.stopSeconds) / 60.0;
}

std::int32_t Toward(std::uint32_t from, std::uint32_t to) {
    return to > from ? 1 : to < from ? -1 : 0;
}

Robot* FindRobot(std::vector<Robot>& robots, std::uint64_t id) {
    const auto found = std::ranges::lower_bound(robots, EntityId{id}, {}, &Robot::id);
    return found != robots.end() && found->id.value == id ? &*found : nullptr;
}

// The elevator step of the building that began at that minute.
std::optional<std::size_t> StepOf(const Robot& robot, std::uint64_t building, double starts) {
    for (std::size_t step = 0; step != robot.route.size(); ++step) {
        const RouteStep& each = robot.route[step];
        if (each.kind == StepKind::Elevator && each.building.value == building && each.starts == starts) {
            return step;
        }
    }
    return std::nullopt;
}

}  // anonymous namespace

ElevatorRules RulesOf(const NavSettings& nav) noexcept {
    return ElevatorRules{
        .minFloors = static_cast<std::uint32_t>(nav.minElevatorFloors),
        .floorsPerCar = static_cast<std::uint32_t>(nav.floorsPerElevator),
        .places = static_cast<std::uint32_t>(nav.elevatorPlaces),
        .floorsPerMinute = static_cast<std::uint32_t>(nav.elevatorFloorsPerMinute),
        .stopSeconds = static_cast<std::uint32_t>(nav.elevatorStopSeconds),
        .lobbySeconds = static_cast<std::uint32_t>(nav.elevatorLobbySeconds),
        .hallSeconds = static_cast<std::uint32_t>(nav.elevatorHallSeconds)};
}

std::uint32_t CarsOf(std::uint32_t floors, const ElevatorRules& rules) noexcept {
    if (floors < rules.minFloors) {
        return 0;
    }
    return floors <= rules.floorsPerCar ? 1 : 2;
}

double CycleMinutes(std::uint32_t floors, const ElevatorRules& rules) noexcept {
    if (floors < 2) {
        return 0.0;
    }
    return 2.0 * static_cast<double>(floors - 1) *
           (MoveMinutes(rules) + StopMinutes(rules));
}

double ReachMinutes(const RouteStep& step, const ElevatorRules& rules) noexcept {
    return static_cast<double>(step.fromFloor == 0 ? rules.lobbySeconds : rules.hallSeconds) / 60.0;
}

// REQ-355
LiftMinutes LiftMinutesFor(std::uint32_t floors, std::uint32_t apart, const ElevatorRules& rules) noexcept {
    const double cycle = CycleMinutes(floors, rules);
    const double ride = static_cast<double>(apart) * (MoveMinutes(rules) + StopMinutes(rules));
    const double cars = std::max(1U, CarsOf(floors, rules));
    const double reach = static_cast<double>(std::max(rules.lobbySeconds, rules.hallSeconds)) / 60.0;
    return {.worst = reach + cycle + ride, .usual = (cycle / (4.0 * cars)) + ride};
}

double CarFloorAt(const Lift& lift, double time) noexcept {
    const std::vector<LiftLeg>& legs = lift.legs;
    if (legs.empty()) {
        return lift.floor;
    }
    const auto after = std::ranges::upper_bound(legs, time, {}, &LiftLeg::starts);
    if (after == legs.begin()) {
        return legs.front().from;
    }
    const LiftLeg& leg = *std::prev(after);
    const double part = leg.ends > leg.starts ? std::clamp((time - leg.starts) / (leg.ends - leg.starts), 0.0, 1.0) : 1.0;
    return std::lerp(static_cast<double>(leg.from), static_cast<double>(leg.to), part);
}

struct Elevators::Bank {
    const ElevatorRules& rules;
    std::vector<Rider>& riders;
    std::vector<Robot>& robots;
    std::uint64_t building;
    double now;  // The minute it runs from.
    const Ended& ended;
    std::array<Lift, 2> cars{};
    std::uint32_t count{};

    bool Waits(const Rider& rider, const Lift& car) const { return rider.car == car.car && !rider.aboard; }

    // Somebody on board or waiting needs the car further on that way.
    bool Needed(const Lift& car, std::int32_t way) const {
        return std::ranges::any_of(riders, [&](const Rider& rider) {
            return rider.car == car.car && Toward(car.floor, rider.aboard ? rider.to : rider.from) == way;
        });
    }

    bool WaitsHere(const Lift& car, std::int32_t way) const {
        return std::ranges::any_of(riders, [&](const Rider& rider) {
            return Waits(rider, car) && rider.from == car.floor && Toward(rider.from, rider.to) == way;
        });
    }

    static void Draw(Lift& car, double starts, double ends, std::uint32_t from) {
        std::vector<LiftLeg>& drawn = car.legs;
        if (!drawn.empty() && from != car.floor && drawn.back().ends == starts && drawn.back().to == from &&
            Toward(drawn.back().from, from) == Toward(from, car.floor)) {
            drawn.back().ends = ends;
            drawn.back().to = car.floor;
            return;
        }
        drawn.push_back({.starts = starts, .ends = ends, .from = from, .to = car.floor});
    }

    void Open(Lift& car, double time) {
        car.state = LiftState::Standing;
        car.at = time + StopMinutes(rules);
        Draw(car, time, car.at, car.floor);
        car.heading = NextWay(car);
        Board(car);
    }

    // Those who go its way get in, as many as it holds, before the doors shut.
    void Board(const Lift& car) {
        std::uint64_t taken = 0;
        std::uint32_t aboard = 0;
        for (const Rider& rider : riders) {
            if (rider.car == car.car && rider.aboard) {
                taken |= std::uint64_t{1} << rider.place;
                ++aboard;
            }
        }
        for (Rider& rider : riders) {
            if (aboard >= rules.places) {
                break;
            }
            if (!Waits(rider, car) || rider.from != car.floor || Toward(rider.from, rider.to) != car.heading) {
                continue;
            }
            rider.aboard = true;
            rider.place = static_cast<std::uint32_t>(std::countr_one(taken));
            taken |= std::uint64_t{1} << rider.place;
            ++aboard;
            Robot& robot = *FindRobot(robots, rider.robot);
            RouteStep& step = robot.route[*StepOf(robot, building, rider.starts)];
            step.boards = car.at;
            step.place = rider.place;
        }
    }

    // On to the next floor.
    void Go(Lift& car, double time, std::int32_t way) {
        const std::uint32_t from = car.floor;
        car.heading = way;
        car.floor = way > 0 ? from + 1 : from - 1;
        car.state = LiftState::Moving;
        car.at = time + MoveMinutes(rules);
        Draw(car, time, car.at, from);
    }

    void Rest(Lift& car) {
        car.state = LiftState::Idle;
        car.heading = 0;
    }

    // The way it goes next: on as it was while it is needed there, else back,
    // or 0 if nobody needs it. One that was idle goes to who called first.
    std::int32_t NextWay(const Lift& car) const {
        if (car.heading == 0) {
            const auto first = std::ranges::find(riders, car.car, &Rider::car);
            if (first == riders.end()) {
                return 0;
            }
            return first->from == car.floor ? Toward(first->from, first->to) : Toward(car.floor, first->from);
        }
        for (const std::int32_t way : {car.heading, -car.heading}) {
            if (Needed(car, way) || WaitsHere(car, way)) {
                return way;
            }
        }
        return 0;
    }

    void Leave(Lift& car) {
        const std::int32_t way = NextWay(car);
        if (way == 0) {
            Rest(car);
            return;
        }
        // Nobody is left to ride on that way: it opens again for those who
        // wait here to go the other.
        if (!Needed(car, way)) {
            Open(car, car.at);
            return;
        }
        Go(car, car.at, way);
    }

    void Reach(Lift& car) {
        const double time = car.at;
        bool out = false;
        for (std::size_t at = 0; at < riders.size();) {
            const Rider rider = riders[at];
            if (rider.car != car.car || !rider.aboard || rider.to != car.floor) {
                ++at;
                continue;
            }
            out = true;
            riders.erase(riders.begin() + static_cast<std::ptrdiff_t>(at));
            End(rider, time);
        }
        const std::int32_t way = NextWay(car);
        if (out || (way != 0 && WaitsHere(car, way))) {
            Open(car, time);
        } else if (way != 0) {
            Go(car, time, way);
        } else {
            Rest(car);
        }
    }

    void End(const Rider& rider, double time) {
        Robot& robot = *FindRobot(robots, rider.robot);
        const std::size_t step = *StepOf(robot, building, rider.starts);
        const double planned = robot.route[step].ends;
        robot.route[step].ends = time;
        ended(robot, step, planned);
    }

    // Minutes until the car could take a call made at `time`.
    double Until(const Lift& car, const Rider& call, double time) const {
        const double free = car.state == LiftState::Idle ? 0.0 : std::max(0.0, car.at - time);
        const auto apart = [](std::uint32_t one, std::uint32_t other) {
            return static_cast<double>(one > other ? one - other : other - one);
        };
        double floors = apart(car.floor, call.from);
        std::uint32_t stops = 0;
        std::uint32_t end = car.floor;
        for (const Rider& rider : riders) {
            if (rider.car != car.car) {
                continue;
            }
            ++stops;
            for (const std::uint32_t floor : {rider.from, rider.to}) {
                if (Toward(end, floor) == car.heading && !(rider.aboard && floor == rider.from)) {
                    end = floor;
                }
            }
        }
        const bool onItsWay = car.heading == 0 || (Toward(call.from, call.to) == car.heading &&
                                                   Toward(car.floor, call.from) != -car.heading);
        if (!onItsWay) {
            floors = apart(car.floor, end) + apart(end, call.from);
        }
        return free + (floors * MoveMinutes(rules)) + (stops * StopMinutes(rules));
    }

    void Answer(Rider& call) {
        std::uint32_t best = 0;
        for (std::uint32_t car = 1; car < count; ++car) {
            if (Until(cars.at(car), call, call.called) < Until(cars.at(best), call, call.called) - 1e-9) {
                best = car;
            }
        }
        Lift& car = cars.at(best);
        call.car = best;
        Robot& robot = *FindRobot(robots, call.robot);
        robot.route[*StepOf(robot, building, call.starts)].car = best;
        if (car.state == LiftState::Standing && car.floor == call.from) {
            if (car.heading == 0) {
                car.heading = Toward(call.from, call.to);
            }
            Board(car);
        }
        if (car.state != LiftState::Idle) {
            return;
        }
        const double time = std::max({call.called, car.at, now});
        if (car.floor == call.from) {
            Open(car, time);
        } else {
            Go(car, time, Toward(car.floor, call.from));
        }
    }

    void Run(double until) {
        while (true) {
            const auto call = std::ranges::find(riders, kNoCar, &Rider::car);
            double next = call != riders.end() ? call->called : until;
            Lift* mover = nullptr;
            for (std::uint32_t car = 0; car < count; ++car) {
                if (cars.at(car).state != LiftState::Idle && cars.at(car).at < next) {
                    mover = &cars.at(car);
                    next = mover->at;
                }
            }
            if (mover != nullptr) {
                mover->state == LiftState::Standing ? Leave(*mover) : Reach(*mover);
            } else if (call != riders.end()) {
                Answer(*call);
            } else {
                return;
            }
        }
    }
};

void Elevators::Rebuild(const std::vector<Robot>& robots, const ElevatorRules& rules, Tick tick) {
    calls_.clear();
    riders_.clear();
    const auto known = static_cast<double>(tick + 1);
    for (const Robot& robot : robots) {
        Expect(robot, rules);
        for (const RouteStep& step : robot.route) {
            const double at = step.starts + ReachMinutes(step, rules);
            // Whoever has got in rides, however long the walk is now.
            if (step.kind == StepKind::Elevator && (at < known || step.boards > 0.0)) {
                calls_.erase({at, robot.id.value, step.building.value, step.starts});
                if (step.ends > known) {
                    riders_[step.building.value].push_back({.called = at, .starts = step.starts, .robot = robot.id.value, .from = step.fromFloor,
                                                            .to = step.toFloor, .car = step.car, .place = step.place,
                                                            .aboard = step.boards > 0.0});
                }
            }
        }
    }
    for (auto& [building, waiting] : riders_) {
        std::ranges::sort(waiting, {}, [](const Rider& rider) { return std::pair{rider.called, rider.robot}; });
    }
}

void Elevators::Expect(const Robot& robot, const ElevatorRules& rules) {
    for (const RouteStep& step : robot.route) {
        if (step.kind == StepKind::Elevator && step.boards == 0.0) {
            calls_.insert({step.starts + ReachMinutes(step, rules), robot.id.value, step.building.value, step.starts});
        }
    }
}

// REQ-355
void Elevators::Run(std::vector<Lift>& lifts, std::vector<Robot>& robots, const City& city, const ElevatorRules& rules,
                    Tick tick, const Ended& ended) {
    const auto until = static_cast<double>(tick + 1);
    std::set<std::uint64_t> busy;
    for (const auto& [building, riders] : riders_) {
        busy.insert(building);
    }
    for (const Lift& lift : lifts) {
        if (lift.state != LiftState::Idle) {
            busy.insert(lift.building.value);
        }
    }
    for (Lift& lift : lifts) {
        std::erase_if(lift.legs, [until](const LiftLeg& leg) { return leg.ends < until - 1.0; });
    }
    // Whoever gets out may call the lift of the next building within the minute.
    do {
        while (!calls_.empty() && calls_.begin()->at < until) {
            const Call call = *calls_.begin();
            calls_.erase(calls_.begin());
            // A call whose robot changed its plans since is void.
            const Robot* robot = FindRobot(robots, call.robot);
            const auto step = robot != nullptr ? StepOf(*robot, call.building, call.starts) : std::nullopt;
            std::vector<Rider>* riders = step && robot->route[*step].boards == 0.0 ? &riders_[call.building] : nullptr;
            if (riders != nullptr && std::ranges::none_of(*riders, [&](const Rider& rider) { return rider.robot == call.robot; })) {
                riders->push_back({.called = call.at, .starts = call.starts, .robot = call.robot, .from = robot->route[*step].fromFloor,
                                   .to = robot->route[*step].toFloor, .car = kNoCar});
                busy.insert(call.building);
            }
        }
        for (const std::uint64_t id : busy) {
            const Building* building = city.FindBuilding(EntityId{id});
            const std::uint32_t floors = building != nullptr ? building->floors : 0;
            std::vector<Rider>& riders = riders_[id];
            std::erase_if(riders, [&](const Rider& rider) {
                const Robot* robot = FindRobot(robots, rider.robot);
                return rider.from >= floors || rider.to >= floors || robot == nullptr || !StepOf(*robot, id, rider.starts);
            });
            std::ranges::sort(riders, {}, [](const Rider& rider) { return std::pair{rider.called, rider.robot}; });
            Bank bank{.rules = rules, .riders = riders, .robots = robots, .building = id, .now = until - 1.0, .ended = ended,
                      .count = CarsOf(floors, rules)};
            if (bank.count != 0) {
                const auto placeOf = [&](std::uint32_t car) {
                    return std::ranges::lower_bound(lifts, std::pair{id, car}, {},
                                                    [](const Lift& lift) { return std::pair{lift.building.value, lift.car}; });
                };
                for (std::uint32_t car = 0; car < bank.count; ++car) {
                    const auto found = placeOf(car);
                    bank.cars.at(car) = found != lifts.end() && found->building.value == id && found->car == car
                                            ? *found
                                            : Lift{.building = EntityId{id}, .car = car};
                }
                // Those of a car that is gone, or that stands idle as if nobody
                // had called it - after a change of the settings - call again.
                for (Rider& rider : riders) {
                    if (rider.car != kNoCar && (rider.car >= bank.count || bank.cars.at(rider.car).state == LiftState::Idle)) {
                        FindRobot(robots, rider.robot)->route[*StepOf(*FindRobot(robots, rider.robot), id, rider.starts)].boards = 0.0;
                        rider.car = kNoCar;
                        rider.aboard = false;
                    }
                }
                bank.Run(until);
                // Nobody's minutes run out while it still waits or rides.
                for (std::size_t at = 0; at < riders.size(); ++at) {
                    const Robot& robot = *FindRobot(robots, riders[at].robot);
                    if (robot.route[*StepOf(robot, id, riders[at].starts)].ends <= until) {
                        bank.End(Rider{riders[at]}, until + 1.0);
                    }
                }
                for (std::uint32_t car = 0; car < bank.count; ++car) {
                    const auto found = placeOf(car);
                    if (found != lifts.end() && found->building.value == id && found->car == car) {
                        *found = bank.cars.at(car);
                    } else if (bank.cars.at(car) != Lift{.building = EntityId{id}, .car = car}) {
                        lifts.insert(found, bank.cars.at(car));
                    }
                }
            }
            if (bank.count == 0 || riders.empty()) {
                riders_.erase(id);
            }
        }
        busy.clear();
    } while (!calls_.empty() && calls_.begin()->at < until);
}

void Elevators::Tidy(std::vector<Lift>& lifts, const City& city, const ElevatorRules& rules) {
    std::erase_if(lifts, [&](const Lift& lift) {
        const Building* building = city.FindBuilding(lift.building);
        return building == nullptr || lift.car >= CarsOf(building->floors, rules) || lift.floor >= building->floors;
    });
}

std::size_t Elevators::Riders() const noexcept {
    std::size_t count = 0;
    for (const auto& [building, riders] : riders_) {
        count += riders.size();
    }
    return count;
}

}  // namespace mechapunk::sim
