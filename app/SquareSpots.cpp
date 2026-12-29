// REQ-311, REQ-313
// See SquareSpots.hpp.

#include "SquareSpots.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <optional>
#include <utility>

#include <glm/geometric.hpp>
#include <glm/trigonometric.hpp>

#include "CentreLook.hpp"
#include "mechapunk/sim/Centre.hpp"

namespace mechapunk {
namespace {

using glm::vec3;

// Half a robot's width, and how much further out a way turns.
constexpr float kBody = 0.3F;
constexpr float kTurn = 0.05F;
// Half the lot, less a robot.
constexpr float kReach = (static_cast<float>(sim::kSquareLotMeters) * 0.5F) - kBody;
// How far the monument's plinth reaches (assets/forma/centre_monument.forma).
constexpr float kMonument = 5.0F;

// Something to walk round: a box on the ground, turned about its middle.
struct Block {
    vec3 middle{0.0F};
    float halfX{};
    float halfZ{};
    float yawDegrees{};

    [[nodiscard]] vec3 Local(vec3 point) const {
        const float yaw = glm::radians(yawDegrees);
        const vec3 off = point - middle;
        return {(off.x * std::cos(yaw)) - (off.z * std::sin(yaw)), 0.0F, (off.x * std::sin(yaw)) + (off.z * std::cos(yaw))};
    }
    [[nodiscard]] vec3 World(vec3 local) const {
        const float yaw = glm::radians(yawDegrees);
        return middle + vec3{(local.x * std::cos(yaw)) + (local.z * std::sin(yaw)), 0.0F,
                             (local.z * std::cos(yaw)) - (local.x * std::sin(yaw))};
    }
    // Whether a robot `room` wide each side of the line from a to b hits it.
    [[nodiscard]] bool Hits(vec3 a, vec3 b, float room) const {
        const vec3 from = Local(a);
        const vec3 step = Local(b) - from;
        float enter = 0.0F;
        float leave = 1.0F;
        for (const auto& [at, by, half] : {std::array{from.x, step.x, halfX + room}, std::array{from.z, step.z, halfZ + room}}) {
            if (std::abs(by) < 1e-6F) {
                if (std::abs(at) >= half) {
                    return false;
                }
                continue;
            }
            const float one = (-half - at) / by;
            const float other = (half - at) / by;
            enter = std::max(enter, std::min(one, other));
            leave = std::min(leave, std::max(one, other));
        }
        return enter < leave;
    }
};

const std::vector<Block>& Blocks() {
    static const std::vector<Block> blocks = [] {
        std::vector<Block> made{{.middle = vec3(0.0F), .halfX = kMonument, .halfZ = kMonument}};
        for (const FloodLamp& flood : kMonumentFloods) {
            made.push_back({.middle = {flood.lens.x, 0.0F, flood.lens.z}, .halfX = 0.4F, .halfZ = 0.4F});
        }
        const SquareShape& square = ShapeOfSquare();
        for (const SquareSlab& slab : square.slabs) {
            // The beds; the trees stand in them.
            if (slab.size.y > 0.3F) {
                made.push_back({.middle = slab.middle, .halfX = slab.size.x * 0.5F, .halfZ = slab.size.z * 0.5F});
            }
        }
        for (const ParkProp& prop : square.props) {
            if (prop.kind == PropKind::Bench) {
                made.push_back({.middle = prop.offset, .halfX = 0.85F, .halfZ = 0.3F, .yawDegrees = prop.yawDegrees});
            } else if (prop.kind == PropKind::StreetLamp) {
                made.push_back({.middle = prop.offset, .halfX = 0.2F, .halfZ = 0.2F});
            }
        }
        return made;
    }();
    return blocks;
}

bool Clear(vec3 a, vec3 b, float room) {
    return std::ranges::none_of(Blocks(), [&](const Block& block) { return block.Hits(a, b, room); });
}

vec3 Forward(float yawDegrees) {
    const float yaw = glm::radians(yawDegrees);
    return {std::sin(yaw), 0.0F, std::cos(yaw)};
}

vec3 OnPaving(vec3 point) {
    point.y = 0.0F;
    for (const SquareSlab& slab : ShapeOfSquare().slabs) {
        if (slab.size.y < 0.3F && std::abs(point.x - slab.middle.x) <= slab.size.x * 0.5F &&
            std::abs(point.z - slab.middle.z) <= slab.size.z * 0.5F) {
            point.y = std::max(point.y, slab.size.y);
        }
    }
    return point;
}

// The middles of the groups: spread over the open paving, clear of the
// performer's room and of the corner kept for the metro.
std::vector<vec3> Groups(std::size_t count) {
    constexpr float kRoom = 1.7F;    // Round a group's middle.
    constexpr float kApart = 7.5F;   // Between two groups.
    constexpr int kStep = 2;
    std::vector<vec3> open;
    for (int z = -50; z <= 50; z += kStep) {
        for (int x = -50; x <= 50; x += kStep) {
            const vec3 at{static_cast<float>(x), 0.0F, static_cast<float>(z)};
            const bool metro = at.x < kMetroExitX + kRoom && at.z > kMetroExitZ - kRoom;
            if (!metro && glm::distance(at, kPerformerSpot) > kPerformerRoomMeters + kRoom && Clear(at, at + vec3{0.01F, 0.0F, 0.0F}, kRoom)) {
                open.push_back(at);
            }
        }
    }
    // Nearest the monument first, a little out of order so they stand in no rows.
    const auto order = [](vec3 at) {
        const auto key = static_cast<std::uint32_t>((static_cast<int>(at.x) * 73856093) ^ (static_cast<int>(at.z) * 19349663));
        return glm::length(at) + (static_cast<float>((key * 2654435761U) >> 24U) * 0.08F);
    };
    std::ranges::sort(open, {}, order);
    std::vector<vec3> groups;
    for (const vec3 at : open) {
        if (groups.size() < count &&
            std::ranges::none_of(groups, [&](vec3 other) { return glm::distance(at, other) < kApart; })) {
            groups.push_back(at);
        }
    }
    return groups;
}

std::vector<SquareSpot> MakeSpots() {
    std::vector<SquareSpot> spots;
    for (const SquareSeat& seat : SquareSeats()) {
        spots.push_back({.position = seat.position, .yawDegrees = seat.yawDegrees, .seated = true});
    }
    const std::size_t standing = sim::kSquarePlaces - spots.size();
    float turn = 0.0F;
    for (const vec3 middle : Groups(standing / kTalkers)) {
        turn += 37.0F;
        for (const float at : {0.0F, 80.0F, 175.0F, 265.0F}) {
            const vec3 out = Forward(turn + at);
            // Each looks at the middle of the group.
            spots.push_back({.position = OnPaving(middle + (out * 0.85F)), .yawDegrees = std::fmod(turn + at + 180.0F, 360.0F)});
        }
    }
    return spots;
}

// The turning points of the ways, and from each the next one on the shortest
// way to a corner.
struct Ways {
    std::vector<vec3> points;  // The corner first.
    std::vector<std::size_t> next;
    std::vector<float> length;
};

Ways MakeWays(vec3 goal) {
    Ways ways{.points = {goal}, .next = {}, .length = {}};
    for (const Block& block : Blocks()) {
        for (const auto& [x, z] : {std::pair{-1.0F, -1.0F}, std::pair{1.0F, -1.0F}, std::pair{1.0F, 1.0F}, std::pair{-1.0F, 1.0F}}) {
            const vec3 at = block.World({x * (block.halfX + kBody + kTurn), 0.0F, z * (block.halfZ + kBody + kTurn)});
            if (std::abs(at.x) < kReach && std::abs(at.z) < kReach && Clear(at, at + vec3{0.001F, 0.0F, 0.0F}, kBody)) {
                ways.points.push_back(at);
            }
        }
    }
    const std::size_t count = ways.points.size();
    ways.next.assign(count, 0);
    ways.length.assign(count, std::numeric_limits<float>::max());
    ways.length[0] = 0.0F;
    std::vector<bool> settled(count, false);
    for (std::size_t round = 0; round < count; ++round) {
        std::size_t now = count;
        for (std::size_t point = 0; point < count; ++point) {
            if (!settled[point] && (now == count || ways.length[point] < ways.length[now])) {
                now = point;
            }
        }
        settled[now] = true;
        for (std::size_t point = 0; point < count; ++point) {
            const float length = ways.length[now] + glm::distance(ways.points[now], ways.points[point]);
            if (!settled[point] && length < ways.length[point] && Clear(ways.points[now], ways.points[point], kBody)) {
                ways.length[point] = length;
                ways.next[point] = now;
            }
        }
    }
    return ways;
}

const Ways& WaysTo(SquareCorner corner) {
    static const std::array<Ways, 2> ways{MakeWays(CornerPoint(SquareCorner::SouthWest)),
                                          MakeWays(CornerPoint(SquareCorner::SouthEast))};
    return ways.at(static_cast<std::size_t>(corner));
}

const Ways& WaysToMusic() {
    static const Ways ways = MakeWays(kPerformerSpot);
    return ways;
}

// The turning points from `at` to where the ways lead.
void Follow(const Ways& ways, vec3 at, std::vector<vec3>& way) {
    std::size_t first = 0;
    float shortest = std::numeric_limits<float>::max();
    for (std::size_t point = 0; point < ways.points.size(); ++point) {
        const float length = ways.length[point] + glm::distance(vec3{at.x, 0.0F, at.z}, ways.points[point]);
        if (length < shortest && Clear(at, ways.points[point], kBody)) {
            shortest = length;
            first = point;
        }
    }
    if (shortest == std::numeric_limits<float>::max()) {
        // Hemmed in: by the nearest turning point.
        const auto apart = [&](vec3 point) { return glm::distance(vec3{at.x, 0.0F, at.z}, point); };
        first = static_cast<std::size_t>(std::ranges::min_element(ways.points, {}, apart) - ways.points.begin());
    }
    for (std::size_t point = first; point != 0; point = ways.next[point]) {
        way.push_back(OnPaving(ways.points[point]));
    }
    way.push_back(OnPaving(ways.points[0]));
}

// The crowd's rows, and the ring outside them that ways keep to. REQ-313
constexpr std::array kRows{3.6F, 4.5F, 5.4F, 6.3F};
constexpr float kRound = 7.2F;
// The listeners stand one behind the other, so that a robot has room between
// two columns; so many columns each side of the middle, and behind the
// performer it is open.
constexpr float kColumnDegrees = 19.6F;
constexpr int kColumns = 6;

vec3 FromMusic(float yawDegrees, float metres) { return OnPaving(kPerformerSpot + (Forward(yawDegrees) * metres)); }

float YawFromMusic(vec3 at) { return glm::degrees(std::atan2(at.x - kPerformerSpot.x, at.z - kPerformerSpot.z)); }

float MetresFromMusic(vec3 at) { return glm::length(vec3{at.x - kPerformerSpot.x, 0.0F, at.z - kPerformerSpot.z}); }

// Along the ring outside the crowd, the shorter way.
void RoundCrowd(float fromYaw, float toYaw, std::vector<vec3>& way) {
    const float turn = std::remainder(toYaw - fromYaw, 360.0F);
    const int steps = std::max(1, static_cast<int>(std::ceil(std::abs(turn) / 12.0F)));
    for (int step = 0; step <= steps; ++step) {
        way.push_back(FromMusic(fromYaw + (turn * static_cast<float>(step) / static_cast<float>(steps)), kRound));
    }
}

// Where the leg from a to b comes into the ring and leaves it, as shares of it.
std::optional<std::pair<float, float>> ThroughCrowd(vec3 a, vec3 b) {
    const vec3 step{b.x - a.x, 0.0F, b.z - a.z};
    const vec3 off{a.x - kPerformerSpot.x, 0.0F, a.z - kPerformerSpot.z};
    const float square = glm::dot(step, step);
    const float half = glm::dot(off, step);
    const float under = (half * half) - (square * (glm::dot(off, off) - (kRound * kRound)));
    if (square < 1e-6F || under <= 1e-3F * square) {
        return std::nullopt;
    }
    const float enter = (-half - std::sqrt(under)) / square;
    const float leave = (-half + std::sqrt(under)) / square;
    if (leave <= 1e-3F || enter >= 1.0F - 1e-3F) {
        return std::nullopt;
    }
    return std::pair{enter, leave};
}

// The aisle beside `yaw` that is nearer to `toward`; outside the columns there
// is room everywhere.
float AisleBeside(float yaw, float toward) {
    const float column = std::round(yaw / kColumnDegrees);
    if (std::abs(yaw) > (static_cast<float>(kColumns) + 0.5F) * kColumnDegrees) {
        return yaw;
    }
    float side = yaw - (column * kColumnDegrees);
    if (std::abs(side) < 1.0F) {
        side = std::remainder(toward - yaw, 360.0F);  // In a column: either will do.
    }
    return (column + (side < 0.0F ? -0.5F : 0.5F)) * kColumnDegrees;
}

// Nobody walks through the crowd, or over the performer's place.
std::vector<vec3> PastCrowd(const std::vector<vec3>& way) {
    std::vector<vec3> past{way.front()};
    for (std::size_t leg = 1; leg < way.size(); ++leg) {
        const vec3 a = way[leg - 1];
        const vec3 b = way[leg];
        if (const auto through = ThroughCrowd(a, b)) {
            RoundCrowd(YawFromMusic(glm::mix(a, b, std::max(0.0F, through->first))),
                       YawFromMusic(glm::mix(a, b, std::min(1.0F, through->second))), past);
        }
        past.push_back(b);
    }
    return past;
}

// From a spot onto the paving: out of a bench and a step away from it.
std::vector<vec3> OffTheSpot(std::size_t spot) {
    const SquareSpot& from = SquareSpots().at(spot);
    std::vector<vec3> way{from.position};
    if (from.seated) {
        way.push_back(OnPaving(from.position + (Forward(from.yawDegrees) * 0.75F)));
    }
    return way;
}

}  // namespace

const std::vector<SquareSpot>& SquareSpots() {
    static const std::vector<SquareSpot> spots = MakeSpots();
    return spots;
}

std::size_t SquareSeatCount() { return SquareSeats().size(); }

vec3 CornerPoint(SquareCorner corner) {
    return {corner == SquareCorner::SouthWest ? -kReach : kReach, 0.0F, kReach};
}

std::vector<vec3> SquareWay(std::size_t spot, SquareCorner corner) {
    std::vector<vec3> way = OffTheSpot(spot);
    Follow(WaysTo(corner), way.back(), way);
    return PastCrowd(way);
}

std::vector<vec3> SquareWayFrom(vec3 at, std::size_t spot, SquareCorner corner) {
    std::vector<vec3> way{at};
    if (const std::vector<vec3> off = OffTheSpot(spot); off.size() > 1 && glm::distance(at, off.front()) < glm::distance(off.front(), off.back())) {
        way.push_back(off.back());  // Still between the bench and the paving.
    } else if (const float metres = MetresFromMusic(at); metres < kRows.front() - 0.5F) {
        way.push_back(FromMusic(180.0F, kRound));  // The performer, by its open side.
    } else if (metres < kRound - 0.01F) {
        const float aisle = AisleBeside(YawFromMusic(at), YawFromMusic(CornerPoint(corner)));
        way.push_back(FromMusic(aisle, metres));
        way.push_back(FromMusic(aisle, kRound));
    }
    std::vector<vec3> rest{way.back()};
    Follow(WaysTo(corner), way.back(), rest);
    rest = PastCrowd(rest);
    way.insert(way.end(), rest.begin() + 1, rest.end());
    return way;
}

const std::vector<SquareSpot>& CrowdSpots() {
    static const std::vector<SquareSpot> spots = [] {
        // The performer looks at the station's side, where its crowd comes from.
        std::vector<SquareSpot> made{{.position = OnPaving(kPerformerSpot)}};
        for (const float row : kRows) {
            // From the middle outwards.
            for (int place = 0; place <= kColumns * 2; ++place) {
                const float yaw = static_cast<float>((place + 1) / 2 * (place % 2 == 0 ? 1 : -1)) * kColumnDegrees;
                // Not drawn up like soldiers: a little nearer or further.
                const float off = static_cast<float>((made.size() * 7U) % 5U) * 0.05F;
                made.push_back({.position = FromMusic(yaw, row + off - 0.1F), .yawDegrees = std::fmod(yaw + 540.0F, 360.0F)});
            }
        }
        return made;
    }();
    return spots;
}

std::vector<vec3> WayToCrowd(std::size_t spot, std::size_t place) {
    std::vector<vec3> way = OffTheSpot(spot);
    Follow(WaysToMusic(), way.back(), way);
    // The last leg goes to the performer's place: only as far as the ring.
    const vec3 before = way[way.size() - 2];
    way.pop_back();
    const vec3 to = CrowdSpots().at(place).position;
    const float from = YawFromMusic(before);
    const float aisle = place == 0 ? 180.0F : AisleBeside(YawFromMusic(to), from);
    RoundCrowd(from, aisle, way);
    if (place != 0) {
        way.push_back(FromMusic(aisle, MetresFromMusic(to)));
    }
    way.push_back(to);
    return way;
}

std::size_t PickSquareSpot(std::uint64_t robot, const std::vector<bool>& taken) {
    const std::size_t seats = std::min(SquareSeatCount(), taken.size());
    const std::size_t groups = (taken.size() - seats) / kTalkers;
    const auto hash = static_cast<std::size_t>((robot * 2654435761ULL) >> 11U);
    const auto seat = [&]() -> std::size_t {
        for (std::size_t step = 0; step < seats; ++step) {
            if (const std::size_t at = (hash + step) % seats; !taken[at]) {
                return at;
            }
        }
        return taken.size();
    };
    // A place in a group with `company`, or in one without.
    const auto stand = [&](bool company) -> std::size_t {
        for (std::size_t step = 0; step < groups; ++step) {
            const std::size_t first = seats + (((hash + step) % groups) * kTalkers);
            const auto members = std::count(taken.begin() + static_cast<std::ptrdiff_t>(first),
                                            taken.begin() + static_cast<std::ptrdiff_t>(first + kTalkers), true);
            if (static_cast<std::size_t>(members) == kTalkers || (members > 0) != company) {
                continue;
            }
            for (std::size_t place = 0; place < kTalkers; ++place) {
                if (!taken[first + place]) {
                    return first + place;
                }
            }
        }
        return taken.size();
    };
    // Two in five would rather sit; one in five starts a group of its own.
    const std::size_t mood = (hash / 7U) % 5U;
    std::array<std::size_t, 3> wishes{stand(true), stand(false), seat()};
    if (mood < 2U) {
        std::ranges::rotate(wishes, wishes.begin() + 2);
    } else if (mood == 2U) {
        std::swap(wishes[0], wishes[1]);
    }
    for (const std::size_t wish : wishes) {
        if (wish < taken.size()) {
            return wish;
        }
    }
    return taken.empty() ? 0 : hash % taken.size();
}

}  // namespace mechapunk
