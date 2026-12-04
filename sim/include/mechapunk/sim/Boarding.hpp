#pragma once

// Places in the cars of a train (task O, step O7). A train has two cars
// (`kCarsPerTrain`); car 0 is the one ahead in the direction of travel at a
// stop. Each car has `seats` seats and `standing` standing places, at most 64
// together, numbered seats first. A car has two doors on each side, 3.4 m
// ahead of and behind its middle.
//
// A booking is (line, run, day, car, place) from one stop of a run to a later
// stop of it; a place is free when nobody holds it on any stop interval
// between the two. The bookings are a cache, never saved: `Rebuild` makes
// them again from the Ride steps of the saved routes.

#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <tuple>
#include <vector>

#include "mechapunk/sim/City.hpp"
#include "mechapunk/sim/Route.hpp"

namespace mechapunk::sim {

struct Robot;

inline constexpr std::uint32_t kCarsPerTrain = 2;
inline constexpr std::uint32_t kDoorsPerCarSide = 2;
inline constexpr std::int32_t kDoorAlongMm = 3400;
inline constexpr std::uint32_t kMaxPlacesPerCar = 64;

// A place in a car's own coordinates, in millimetres from its middle: along
// the train, ahead positive, and across it, right positive.
struct PlacePoint {
    std::int32_t alongMm{};
    std::int32_t acrossMm{};
    bool seated{};
};

// Where place `place` of a car with `seats` seats and `standing` standing
// places is: seats in two rows along the walls (across ±1100), never within
// 600 mm of a door's middle; standing places in the aisle and by the doors;
// everything within ±6500 along and ±1200 across and at least 400 mm apart.
[[nodiscard]] PlacePoint PlaceOf(std::uint32_t place, std::uint32_t seats,
                                 std::uint32_t standing);

// The nearest door to a place on one side of the car: `side` -1 for the left
// (doors 0 behind and 1 ahead) and +1 for the right (2 behind and 3 ahead).
[[nodiscard]] std::uint32_t DoorOf(const PlacePoint& point, std::int8_t side);

struct TrainBooking {
    std::uint32_t car{};
    std::uint32_t place{};
};

class TrainBookings {
public:
    // The first free place, in `preferredCar` and then in the other car, seats
    // first and the lowest index first, free on every stop interval from
    // `fromStop` to `toStop` of a run with `stopCount` stops. Marks it.
    // Nothing when both cars are full, or the ride does not run forward from
    // one stop to a later one of the run. `day` is the service day the run
    // belongs to (the same run number is run again every day).
    [[nodiscard]] std::optional<TrainBooking> Book(
        std::uint32_t line, std::uint32_t run, std::int64_t day,
        std::uint32_t fromStop, std::uint32_t toStop, std::uint32_t stopCount,
        std::uint32_t preferredCar, std::uint32_t seats, std::uint32_t standing);

    // Gives back the place a Ride step holds.
    void Release(const RouteStep& step, std::int64_t day, std::uint32_t stopCount);

    // Forgets everything, then books every Ride step of every walking
    // robot's route. `dayOf` names the service day of a ride step's run.
    void Rebuild(const std::vector<Robot>& robots, const City& city,
                 const std::function<std::int64_t(const RouteStep&)>& dayOf);

    // Drops the runs of service days before `day`.
    void Forget(std::int64_t day);

    [[nodiscard]] std::size_t RunsHeld() const noexcept { return runs_.size(); }

private:
    using RunKey = std::tuple<std::uint32_t, std::uint32_t, std::int64_t>;
    // Per car, per stop interval (stop i to i + 1), a mask of the places taken.
    using CarMasks = std::vector<std::vector<std::uint64_t>>;
    std::map<RunKey, CarMasks> runs_;
};

}  // namespace mechapunk::sim
