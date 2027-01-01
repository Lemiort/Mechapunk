#pragma once

// REQ-343
// What the page of a train's car shows: plain functions of the timetable
// and the robots' booked rides, so the page only draws what these return.

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "Selection.hpp"
#include "SimulationHost.hpp"
#include "mechapunk/sim/City.hpp"
#include "mechapunk/sim/Metro.hpp"
#include "mechapunk/sim/Route.hpp"

namespace mechapunk {

enum class TrainDoing : std::uint8_t { InDepot, LeavingDepot, EnteringDepot, AtStation, Running, Turning };

// A station a train comes to, and the minute it arrives.
struct NextStop {
    std::uint32_t station{};
    double arrives{};
};

struct TrainFacts {
    TrainDoing doing{TrainDoing::InDepot};
    std::optional<std::uint32_t> station;  // Where it stands, at a station.
    std::optional<NextStop> next;          // None when it goes to its depot next, or stands in it.
    std::uint32_t frontCar{};              // The number of the car ahead.
};

// A robot with a place in a car: in it, or at the doors on its way to or from it.
struct Rider {
    sim::EntityId robot;
    std::uint32_t place{};
    bool settled{};
};

// "Line 3, train 2, car 1", or "Intercity train 2, car 1".
[[nodiscard]] std::string CarName(const TrainCar& car);

// Nothing when the line has no such train.
[[nodiscard]] std::optional<TrainFacts> TrainFactsOf(const sim::City& city, const sim::Metro& metro,
                                                     const TrainCar& car, double time);

// The car a robot on `route` rides in at `time`, or the next one it will, and
// whether it is aboard, from the doors' opening to their shutting. Nothing once
// its rides are over.
struct RiddenCar {
    TrainCar car;
    bool aboard{};
};
[[nodiscard]] std::optional<RiddenCar> RiddenAt(const std::vector<sim::RouteStep>& route, const sim::City& city,
                                                  const sim::Metro& metro, double time);

// REQ-344
// A train of the day's intercity timetable; its minutes are of the day.
enum class IntercityDoing : std::uint8_t { Expected, Arriving, Standing, Leaving, Gone };
struct IntercityFacts {
    IntercityDoing doing{IntercityDoing::Expected};
    std::uint32_t platform{};  // 0 east, 1 west.
    std::uint32_t arrives{};
    std::uint32_t leaves{};
};
// Nothing when the day has no such train.
[[nodiscard]] std::optional<IntercityFacts> IntercityFactsOf(const sim::IntercityLine& line,
                                                             const sim::IntercitySettings& settings,
                                                             std::uint32_t train, double minuteOfDay);
// The newcomers in an intercity car by seat, then the robots getting off it.
[[nodiscard]] std::vector<Rider> NewcomersIn(const std::vector<NewcomerFrame>& expected,
                                             const std::vector<RobotFrame>& robots, const TrainCar& car, double time);

// Everyone in `car` by place, then those at its doors.
[[nodiscard]] std::vector<Rider> RidersOf(const std::vector<RobotFrame>& robots, const sim::City& city,
                                          const sim::Metro& metro, const TrainCar& car, double time);

}  // namespace mechapunk
