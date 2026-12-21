// Elevators as vehicles on a sweep: how many cars a building has, where a car
// is at any minute, and the places booked in each of its passes.
#include "mechapunk/sim/Elevators.hpp"

#include <algorithm>
#include <bit>
#include <cmath>

#include "mechapunk/sim/Settings.hpp"
#include "mechapunk/sim/World.hpp"

namespace mechapunk::sim {

namespace {

// A pass is up while the car climbs and down while it falls; the car arrives
// at floor 0 at the start of a cycle, so every number below counts from there.
constexpr std::uint32_t kPassesAhead = 6;
constexpr double kSlack = 1e-9;

double MoveMinutes(const ElevatorRules& rules) {
    return 1.0 / static_cast<double>(std::max<std::uint32_t>(1, rules.floorsPerMinute));
}

double StopMinutes(const ElevatorRules& rules) {
    return static_cast<double>(rules.stopSeconds) / 60.0;
}

// Minutes into a cycle at which the doors close at `floor` going that way.
double CloseOffset(std::uint32_t floors, std::uint32_t floor, bool up,
                   const ElevatorRules& rules) {
    const double leg = MoveMinutes(rules) + StopMinutes(rules);
    const double top = static_cast<double>(floors - 1);
    return up ? static_cast<double>(floor) * leg + StopMinutes(rules)
              : (2.0 * top - static_cast<double>(floor)) * leg + StopMinutes(rules);
}

// Minutes into a cycle at which the car arrives at `floor` going that way.
double ArriveOffset(std::uint32_t floors, std::uint32_t floor, bool up,
                    const ElevatorRules& rules) {
    const double leg = MoveMinutes(rules) + StopMinutes(rules);
    const double top = static_cast<double>(floors - 1);
    return up ? static_cast<double>(floor) * leg
              : (2.0 * top - static_cast<double>(floor)) * leg;
}

// Minute at which cycle 0 of car `car` starts.
double CarOffset(std::uint32_t floors, std::uint32_t car,
                 const ElevatorRules& rules) {
    const std::uint32_t cars = std::max<std::uint32_t>(1, CarsOf(floors, rules));
    return static_cast<double>(car) * CycleMinutes(floors, rules) /
           static_cast<double>(cars);
}

// The cycle whose close at `offset` minutes is the first at or after `after`.
std::int64_t FirstCycle(double after, double carStart, double offset,
                        double cycle) {
    const double k = (after - carStart - offset) / cycle - kSlack;
    return std::max<std::int64_t>(0, static_cast<std::int64_t>(std::ceil(k)));
}

std::uint64_t PlacesMask(std::uint32_t places) {
    return places >= 64 ? ~std::uint64_t{0} : (std::uint64_t{1} << places) - 1;
}

}  // anonymous namespace

ElevatorRules RulesOf(const NavSettings& nav) noexcept {
    return ElevatorRules{
        .minFloors = static_cast<std::uint32_t>(nav.minElevatorFloors),
        .floorsPerCar = static_cast<std::uint32_t>(nav.floorsPerElevator),
        .places = static_cast<std::uint32_t>(nav.elevatorPlaces),
        .floorsPerMinute = static_cast<std::uint32_t>(nav.elevatorFloorsPerMinute),
        .stopSeconds = static_cast<std::uint32_t>(nav.elevatorStopSeconds)};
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

double PassAt(std::uint32_t floors, std::uint32_t car, std::uint32_t floor,
              bool goingUp, double after, const ElevatorRules& rules) noexcept {
    const double cycle = CycleMinutes(floors, rules);
    const double start = CarOffset(floors, car, rules);
    const double offset = CloseOffset(floors, floor, goingUp, rules);
    const std::int64_t k = FirstCycle(after, start, offset, cycle);
    return start + static_cast<double>(k) * cycle + offset;
}

double BoardingMinute(const RouteStep& step, const ElevatorRules& rules) noexcept {
    const std::uint32_t apart = step.fromFloor > step.toFloor ? step.fromFloor - step.toFloor
                                                               : step.toFloor - step.fromFloor;
    // The doors close after the stop at the first floor; the car arrives at the
    // last before its own stop.
    const double ride = (static_cast<double>(apart) * (MoveMinutes(rules) + StopMinutes(rules))) -
                        StopMinutes(rules);
    return step.ends - ride;
}

double CarFloorAt(std::uint32_t floors, std::uint32_t car, double time,
                  const ElevatorRules& rules) noexcept {
    if (floors < 2) {
        return 0.0;
    }
    const double cycle = CycleMinutes(floors, rules);
    const double leg = MoveMinutes(rules) + StopMinutes(rules);
    double into = std::fmod(time - CarOffset(floors, car, rules), cycle);
    if (into < 0.0) {
        into += cycle;
    }
    const double top = static_cast<double>(floors - 1);
    const bool up = into < top * leg;
    const double along = up ? into : into - (top * leg);
    const double floor = std::floor(along / leg);
    const double inLeg = along - (floor * leg);
    const double moved = std::clamp((inLeg - StopMinutes(rules)) / MoveMinutes(rules), 0.0, 1.0);
    return up ? std::min(top, floor + moved) : std::max(0.0, top - floor - moved);
}

std::optional<ElevatorRide> ElevatorBookings::Book(
    EntityId building, std::uint32_t floors, std::uint32_t from,
    std::uint32_t to, double readyAt, const ElevatorRules& rules) {
    const std::uint32_t cars = CarsOf(floors, rules);
    if (cars == 0 || from == to || from >= floors || to >= floors ||
        rules.places == 0) {
        return std::nullopt;
    }
    const bool up = to > from;
    const double cycle = CycleMinutes(floors, rules);
    const std::uint64_t all = PlacesMask(rules.places);
    const std::uint32_t low = std::min(from, to);
    const std::uint32_t high = std::max(from, to);

    struct Candidate {
        PassKey key;
        std::uint32_t car{};
        std::uint32_t place{};
        double boardsAt{};
        double arrivesAt{};
    };
    std::optional<Candidate> best;
    for (std::uint32_t car = 0; car < cars; ++car) {
        const double start = CarOffset(floors, car, rules);
        const double close = CloseOffset(floors, from, up, rules);
        const std::int64_t first = FirstCycle(readyAt, start, close, cycle);
        for (std::int64_t k = first; k < first + kPassesAhead; ++k) {
            const PassKey key{building.value, car, k, up};
            std::uint64_t taken = 0;
            if (const auto it = passes_.find(key); it != passes_.end()) {
                // A pass booked before construction raised the building holds
                // masks for its old floors only: the floors above are free.
                const auto marked = static_cast<std::uint32_t>(it->second.masks.size());
                for (std::uint32_t i = low; i < std::min(high, marked); ++i) {
                    taken |= it->second.masks[i];
                }
            }
            const std::uint64_t free = ~taken & all;
            if (free == 0) {
                continue;
            }
            const double base = start + static_cast<double>(k) * cycle;
            const double arrives = base + ArriveOffset(floors, to, up, rules);
            if (!best || arrives < best->arrivesAt - kSlack) {
                best = Candidate{key, car,
                                 static_cast<std::uint32_t>(std::countr_zero(free)),
                                 base + close, arrives};
            }
            break;  // later passes of this car arrive later
        }
    }
    if (!best) {
        return std::nullopt;
    }
    Mark(best->key, from, to, floors, best->place, best->arrivesAt);
    return ElevatorRide{best->car, best->place, best->boardsAt, best->arrivesAt};
}

// REQ-161
void ElevatorBookings::Mark(const PassKey& key, std::uint32_t from,
                            std::uint32_t to, std::uint32_t floors,
                            std::uint32_t place, double arrives) {
    Pass& pass = passes_[key];
    pass.lastArrival = std::max(pass.lastArrival, arrives);
    auto& masks = pass.masks;
    // Construction may have raised the building since the pass's first
    // booking: its masks grow to the floors it has now.
    // REQ-162
    if (masks.size() < floors - 1) {
        masks.resize(floors - 1, 0);
    }
    for (std::uint32_t i = std::min(from, to); i < std::max(from, to); ++i) {
        masks[i] |= std::uint64_t{1} << place;
    }
}

void ElevatorBookings::Release(const RouteStep& step, std::uint32_t floors,
                               const ElevatorRules& rules) {
    if (step.kind != StepKind::Elevator || floors < 2 ||
        step.fromFloor == step.toFloor || step.fromFloor >= floors ||
        step.toFloor >= floors || step.place >= 64) {
        return;
    }
    const bool up = step.toFloor > step.fromFloor;
    const double cycle = CycleMinutes(floors, rules);
    const double start = CarOffset(floors, step.car, rules);
    const double arrive = ArriveOffset(floors, step.toFloor, up, rules);
    const auto k = static_cast<std::int64_t>(
        std::llround((step.ends - start - arrive) / cycle));
    const auto it = passes_.find(PassKey{step.building.value, step.car, k, up});
    if (it == passes_.end()) {
        return;
    }
    const auto marked = static_cast<std::uint32_t>(it->second.masks.size());
    for (std::uint32_t i = std::min(step.fromFloor, step.toFloor);
         i < std::min(std::max(step.fromFloor, step.toFloor), marked); ++i) {
        it->second.masks[i] &= ~(std::uint64_t{1} << step.place);
    }
    if (std::ranges::all_of(it->second.masks, [](std::uint64_t m) { return m == 0; })) {
        passes_.erase(it);
    }
}

// REQ-160
void ElevatorBookings::Forget(double minute) {
    std::erase_if(passes_, [minute](const auto& entry) { return entry.second.lastArrival < minute; });
}

void ElevatorBookings::Rebuild(const std::vector<Robot>& robots,
                               const City& city, const ElevatorRules& rules) {
    passes_.clear();
    for (const Robot& robot : robots) {
        for (const RouteStep& step : robot.route) {
            if (step.kind != StepKind::Elevator) {
                continue;
            }
            const Building* building = city.FindBuilding(step.building);
            if (building == nullptr || building->floors < 2 ||
                step.fromFloor == step.toFloor || step.fromFloor >= building->floors ||
                step.toFloor >= building->floors || step.place >= 64) {
                continue;
            }
            const bool up = step.toFloor > step.fromFloor;
            const double cycle = CycleMinutes(building->floors, rules);
            const double start = CarOffset(building->floors, step.car, rules);
            const double arrive =
                ArriveOffset(building->floors, step.toFloor, up, rules);
            const auto k = static_cast<std::int64_t>(
                std::llround((step.ends - start - arrive) / cycle));
            Mark(PassKey{step.building.value, step.car, k, up}, step.fromFloor,
                 step.toFloor, building->floors, step.place, step.ends);
        }
    }
}

}  // namespace mechapunk::sim
