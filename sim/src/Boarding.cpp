// The places in a train's cars: where a seat or a standing place is, which door
// is nearest it, and the cache of which places the routes hold.
#include "mechapunk/sim/Boarding.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdlib>

#include "mechapunk/sim/World.hpp"

namespace mechapunk::sim {

namespace {

constexpr std::int32_t kSeatAcrossMm = 1100;
// The car of task T (assets/forma/metro_*.forma): a seat's middle 0.9 m from
// a door's clears the 1.3 m opening with its 0.45 m width; seats and standing
// places keep off the cab (the last 1.7 m at one end) and the gangway at the
// other, the same both ways so a car turned half round stays right. Both
// ends sit on their pitch's grid through the middle, so the places are
// symmetric: 15 seat slots a row, 11 standing rows of three.
constexpr std::int32_t kDoorClearMm = 900;
constexpr std::int32_t kSeatPitchMm = 400;
constexpr std::int32_t kEndMm = 4400;
constexpr std::int32_t kStandPitchMm = 800;
constexpr std::int32_t kStandEndMm = 4000;
constexpr std::int32_t kAisleMm = 500;

std::int32_t DistanceToDoor(std::int32_t along) {
    return std::min(std::abs(along - kDoorAlongMm), std::abs(along + kDoorAlongMm));
}

// The along positions seats may stand at: a fine pitch, none by a door.
const std::vector<std::int32_t>& SeatSlots() {
    static const std::vector<std::int32_t> slots = [] {
        std::vector<std::int32_t> result;
        for (std::int32_t along = -kEndMm; along <= kEndMm; along += kSeatPitchMm) {
            if (DistanceToDoor(along) >= kDoorClearMm) {
                result.push_back(along);
            }
        }
        return result;
    }();
    return slots;
}

// The standing places, the ones by the doors first, then the rest from the
// doors outward.
const std::vector<PlacePoint>& StandingSlots() {
    static const std::vector<PlacePoint> slots = [] {
        std::vector<PlacePoint> result;
        for (std::int32_t along = -kStandEndMm; along <= kStandEndMm;
             along += kStandPitchMm) {
            for (const std::int32_t across : {-kAisleMm, 0, kAisleMm}) {
                result.push_back({along, across, false});
            }
        }
        std::ranges::stable_sort(result, [](const PlacePoint& a, const PlacePoint& b) {
            const auto key = [](const PlacePoint& p) {
                return std::tuple{DistanceToDoor(p.alongMm), std::abs(p.acrossMm),
                                  p.alongMm, p.acrossMm};
            };
            return key(a) < key(b);
        });
        return result;
    }();
    return slots;
}

std::uint64_t Bit(std::uint32_t place) { return std::uint64_t{1} << place; }

}  // anonymous namespace

PlacePoint PlaceOf(std::uint32_t place, std::uint32_t seats, std::uint32_t standing) {
    if (place < seats) {
        // Seats alternate left and right, spread over the free slots.
        const std::vector<std::int32_t>& slots = SeatSlots();
        const std::uint32_t perRow = (seats + 1) / 2;
        const std::uint32_t index = place / 2;
        const std::size_t slot = std::min<std::size_t>(
            slots.size() - 1, static_cast<std::size_t>(index) * slots.size() / perRow);
        const std::int32_t across = place % 2 == 0 ? -kSeatAcrossMm : kSeatAcrossMm;
        return {slots[slot], across, true};
    }
    const std::vector<PlacePoint>& slots = StandingSlots();
    const std::uint32_t index = std::min<std::uint32_t>(
        place - seats, std::max<std::uint32_t>(standing, 1) - 1);
    return slots[std::min<std::size_t>(index, slots.size() - 1)];
}

std::uint32_t DoorOf(const PlacePoint& point, std::int8_t side) {
    const std::uint32_t first = side < 0 ? 0 : kDoorsPerCarSide;
    // Door `first` is behind the middle, the next one ahead of it.
    return first + (point.alongMm < 0 ? 0U : 1U);
}

std::uint8_t NearerPlatformEnd(const City& city, std::uint32_t platform, std::int32_t x,
                             std::int32_t z) {
    const Guideway& guideway = city.guideway;
    if (platform >= guideway.platforms.size()) {
        return 0;
    }
    const Platform& saved = guideway.platforms[platform];
    const TrackSegment& segment = guideway.segments.at(saved.segment);
    const TrackPoint& from = guideway.nodes.at(segment.from.node);
    const TrackPoint& to = guideway.nodes.at(segment.to.node);
    const CityNode& station = city.nodes.at(city.stations.at(saved.station).node.value);
    const double along = static_cast<double>(to.x - from.x) * static_cast<double>(x - station.x) +
                         static_cast<double>(to.z - from.z) * static_cast<double>(z - station.z);
    return along >= 0.0 ? 1 : 0;
}

std::uint8_t AheadEndOfStop(const City& city, std::uint32_t line, std::uint32_t stop) {
    const TransitLine& saved = city.lines.at(line);
    return saved.cycle.at(saved.stops.at(stop).move).forward ? 1 : 0;
}

std::int8_t PlatformSideOfStop(const City& city, std::uint32_t line, std::uint32_t stop) {
    const TransitLine& saved = city.lines.at(line);
    const LineStop& at = saved.stops.at(stop);
    const std::int8_t side = city.guideway.platforms.at(at.platform).side;
    return saved.cycle.at(at.move).forward ? side : static_cast<std::int8_t>(-side);
}

std::optional<TrainBooking> TrainBookings::Book(
    std::uint32_t line, std::uint32_t run, std::int64_t day, std::uint32_t fromStop,
    std::uint32_t toStop, std::uint32_t stopCount, std::uint32_t preferredCar,
    std::uint32_t seats, std::uint32_t standing) {
    const std::uint32_t places = std::min(seats + standing, kMaxPlacesPerCar);
    if (fromStop >= toStop || toStop >= stopCount || places == 0) {
        return std::nullopt;
    }
    const std::uint64_t all = places >= 64 ? ~std::uint64_t{0} : Bit(places) - 1;
    const RunKey key{line, run, day};
    const auto found = runs_.find(key);
    for (std::uint32_t attempt = 0; attempt < kCarsPerTrain; ++attempt) {
        const std::uint32_t car = (preferredCar + attempt) % kCarsPerTrain;
        std::uint64_t taken = 0;
        if (found != runs_.end()) {
            for (std::uint32_t interval = fromStop; interval < toStop; ++interval) {
                taken |= found->second[car][interval];
            }
        }
        const std::uint64_t free = ~taken & all;
        if (free == 0) {
            continue;
        }
        const auto place = static_cast<std::uint32_t>(std::countr_zero(free));
        CarMasks& masks = runs_[key];
        if (masks.empty()) {
            masks.assign(kCarsPerTrain, std::vector<std::uint64_t>(stopCount, 0));
        }
        for (std::uint32_t interval = fromStop; interval < toStop; ++interval) {
            masks[car][interval] |= Bit(place);
        }
        return TrainBooking{car, place};
    }
    return std::nullopt;
}

void TrainBookings::Release(const RouteStep& step, std::int64_t day,
                            std::uint32_t stopCount) {
    if (step.kind != StepKind::Ride || step.fromStop >= step.toStop ||
        step.toStop >= stopCount || step.car >= kCarsPerTrain ||
        step.place >= kMaxPlacesPerCar) {
        return;
    }
    const auto found = runs_.find(RunKey{step.line, step.run, day});
    if (found == runs_.end() || found->second.empty()) {
        return;
    }
    for (std::uint32_t interval = step.fromStop; interval < step.toStop; ++interval) {
        found->second[step.car][interval] &= ~Bit(step.place);
    }
    const bool empty = std::ranges::all_of(found->second, [](const auto& car) {
        return std::ranges::all_of(car, [](std::uint64_t m) { return m == 0; });
    });
    if (empty) {
        runs_.erase(found);
    }
}

void TrainBookings::Rebuild(
    const std::vector<Robot>& robots, const City& city,
    const std::function<std::int64_t(const RouteStep&)>& dayOf) {
    runs_.clear();
    for (const Robot& robot : robots) {
        for (const RouteStep& step : robot.route) {
            if (step.kind != StepKind::Ride || step.line >= city.lines.size() ||
                step.car >= kCarsPerTrain || step.place >= kMaxPlacesPerCar) {
                continue;
            }
            const auto stopCount =
                static_cast<std::uint32_t>(city.lines[step.line].stops.size());
            if (step.fromStop >= step.toStop || step.toStop >= stopCount) {
                continue;
            }
            CarMasks& masks = runs_[RunKey{step.line, step.run, dayOf(step)}];
            if (masks.empty()) {
                masks.assign(kCarsPerTrain, std::vector<std::uint64_t>(stopCount, 0));
            }
            for (std::uint32_t interval = step.fromStop; interval < step.toStop; ++interval) {
                masks[step.car][interval] |= Bit(step.place);
            }
        }
    }
}

void TrainBookings::Forget(std::int64_t day) {
    std::erase_if(runs_, [&](const auto& entry) { return std::get<2>(entry.first) < day; });
}

}  // namespace mechapunk::sim
