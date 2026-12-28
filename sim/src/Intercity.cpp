// REQ-308
// See Intercity.hpp.

#include "mechapunk/sim/Intercity.hpp"

#include <algorithm>
#include <initializer_list>

#include "mechapunk/sim/Centre.hpp"
#include "mechapunk/sim/CentreSettings.hpp"
#include "mechapunk/sim/City.hpp"
#include "mechapunk/sim/GameTime.hpp"
#include "mechapunk/sim/Land.hpp"

namespace mechapunk::sim {

namespace {

// From the end of the station's lot south: where the crossover a train leaves
// the eastern platform by begins and ends, and the one it reaches the western
// platform by, further out.
constexpr std::int32_t kOutFrom = 10;
constexpr std::int32_t kOutTo = 100;
constexpr std::int32_t kInFrom = 110;
constexpr std::int32_t kInTo = 200;

// Nodes and segments, each track's from the buffers outward. Every segment
// runs from its northern to its southern end.
enum Node : std::uint32_t { EastEnd, EastOut, EastIn, EastFar, WestEnd, WestOut, WestIn, WestFar };
enum Segment : std::uint32_t { East0, East1, East2, West0, West1, West2, Out, In };

std::uint64_t WayLength(const Guideway& track, const std::vector<TrackMove>& way) {
    std::uint64_t length = 0;
    for (const TrackMove& move : way) {
        length += track.segments.at(move.segment).lengthMm;
    }
    return length;
}

// Along the platform, across the deck and down the stairs.
constexpr std::uint32_t kAlightFromFirstCar = 83;
constexpr std::uint32_t kAlightPerCar = 17;

// How far from its stop a train is, in meters, so many minutes before it
// stands or after it left.
double MetersFromStop(double minutes) {
    constexpr double kSpeed = kIntercityMetersPerMinute;
    constexpr double kBrake = kIntercityBrakeMeters;
    constexpr double kBraking = 2.0 * kBrake / kSpeed;
    if (minutes < kBraking) {
        const double share = minutes / kBraking;
        return kBrake * share * share;
    }
    return kBrake + (kSpeed * (minutes - kBraking));
}

}  // namespace

IntercityLine LayIntercity(const City& city) {
    const CityCentre& centre = city.centre.value();
    const LandRect lot = LotRect(city, FrontageAtSquare(city, SquareSide::South, kStationWidthMeters),
                                 kStationWidthMeters, kStationDepthMeters);
    const std::int32_t middle = (centre.strip.x0 + centre.strip.x1) / 2;
    const std::int32_t buffers = ((lot.z0 + lot.z1) / 2) - kIntercityBufferMeters;
    IntercityLine line{.track = {}, .platformMeters = kIntercityPlatformMeters};
    Guideway& track = line.track;
    for (const std::int32_t side : {kIntercityTrackMeters, -kIntercityTrackMeters}) {
        const bool east = side > 0;
        for (const std::int32_t z : {buffers, lot.z1 + (east ? kOutFrom : kOutTo), lot.z1 + (east ? kInTo : kInFrom),
                                     centre.strip.z1}) {
            track.nodes.push_back({.x = (middle + side) * 1000, .y = kLevelDeckMm[1], .z = z * 1000});
        }
    }
    const auto lay = [&](Node north, Node south) {
        const TrackPoint& a = track.nodes[north];
        const TrackPoint& b = track.nodes[south];
        // Straight on at both ends, so that a crossover meets its tracks smoothly.
        const std::int32_t third = (b.z - a.z) / 3;
        TrackSegment segment{.from = {.node = north, .side = NodeSide::B},
                             .to = {.node = south, .side = NodeSide::A},
                             .control1 = {.x = a.x, .y = a.y, .z = a.z + third},
                             .control2 = {.x = b.x, .y = b.y, .z = b.z - third},
                             .metersPerMinute = kIntercityMetersPerMinute};
        segment.lengthMm = LayLength(a, segment.control1, segment.control2, b);
        track.segments.push_back(segment);
    };
    lay(EastEnd, EastOut);
    lay(EastOut, EastIn);
    lay(EastIn, EastFar);
    lay(WestEnd, WestOut);
    lay(WestOut, WestIn);
    lay(WestIn, WestFar);
    lay(EastOut, WestOut);
    lay(WestIn, EastIn);
    constexpr std::uint32_t kStop = (kIntercityBufferMeters + kIntercityStopMeters) * 1000;
    for (const Segment segment : {East0, West0}) {
        track.platforms.push_back({.station = 0, .segment = segment, .centerMm = kStop, .side = 1});
    }
    return line;
}

std::vector<std::uint32_t> IntercityArrivals(const IntercitySettings& settings) {
    std::vector<std::uint32_t> arrivals;
    for (std::int64_t train = 0; train < settings.trainsPerDay; ++train) {
        const std::int64_t at = settings.firstArrivalMinute + (train * settings.minutesBetween);
        if (at + settings.standMinutes + kIntercityRunMinutes > kMinutesPerDay) {
            break;
        }
        arrivals.push_back(static_cast<std::uint32_t>(at));
    }
    return arrivals;
}

std::uint32_t IntercityDoorOf(std::uint32_t car, std::uint32_t place) {
    const std::uint32_t rows = kIntercitySeats.at(car) / kIntercityRowSeats;
    return ((place / kIntercityRowSeats) * 2) + 1 < rows ? 1U : 0U;
}

std::uint32_t AlightMeters(std::uint32_t car, std::uint32_t place) {
    const std::uint32_t rows = kIntercitySeats.at(car) / kIntercityRowSeats;
    const std::uint32_t row = place / kIntercityRowSeats;
    const std::uint32_t door = IntercityDoorOf(car, place);
    const std::uint32_t ahead = door == 1 ? row : rows - 1 - row;
    return kAlightFromFirstCar + (kAlightPerCar * car) + (2 * ahead) + door;
}

std::vector<TrackMove> IntercityWay(std::uint32_t platform, bool leaving) {
    const bool east = platform == 0;
    // In on the eastern track and out on the western, whichever the platform.
    std::vector<TrackMove> way;
    const auto go = [&](std::initializer_list<Segment> segments) {
        for (const Segment segment : segments) {
            way.push_back({.segment = segment, .forward = leaving});
        }
    };
    if (leaving) {
        east ? go({East0, Out, West1, West2}) : go({West0, West1, West2});
    } else {
        east ? go({East2, East1, East0}) : go({East2, In, West1, West0});
    }
    return way;
}

std::optional<IntercityTrain> IntercityTrainAt(const IntercityLine& line, const IntercitySettings& settings,
                                               double minuteOfDay) {
    const std::vector<std::uint32_t> arrivals = IntercityArrivals(settings);
    const auto stand = static_cast<double>(settings.standMinutes);
    for (std::uint32_t index = 0; index < arrivals.size(); ++index) {
        IntercityTrain train{.train = index, .platform = index % 2};
        const double since = minuteOfDay - arrivals[index];
        const bool leaving = since >= stand;
        const std::uint64_t length = WayLength(line.track, IntercityWay(train.platform, leaving));
        const std::uint32_t stop = line.track.platforms.at(train.platform).centerMm;
        const double reach = static_cast<double>(length - stop);  // From the stop to the far end.
        const double away = (since < 0.0 ? MetersFromStop(-since) : leaving ? MetersFromStop(since - stand) : 0.0) * 1000.0;
        if (away > reach) {
            continue;
        }
        if (leaving) {
            train.phase = IntercityTrain::Phase::Leaving;
            train.alongMm = stop + away;
        } else {
            train.phase = since < 0.0 ? IntercityTrain::Phase::Arriving : IntercityTrain::Phase::Standing;
            train.alongMm = reach - away;
            train.doors = std::clamp(std::min(since, stand - since) / kIntercityDoorMinutes, 0.0, 1.0);
        }
        return train;
    }
    return std::nullopt;
}

}  // namespace mechapunk::sim
