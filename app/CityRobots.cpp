// Where a robot is drawn: its spot in a room, the ways out of rooms, and its
// position along a walk. A walking robot's trip is the steps the simulation
// saved for it (task O): `RobotPosition` asks `FollowRoute` (CityRoutes.cpp)
// and never invents a metro ride of its own again. Never teleports: every
// position follows a walk.

#include "CityView.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <map>
#include <numbers>
#include <optional>
#include <set>
#include <span>
#include <tuple>
#include <unordered_set>
#include <utility>
#include <vector>
#include <glm/common.hpp>
#include <glm/ext/matrix_transform.hpp>
#include <glm/geometric.hpp>
#include <glm/trigonometric.hpp>
#include "mechapunk/sim/GameTime.hpp"
#include "mechapunk/sim/Random.hpp"
#include "mechapunk/sim/Venues.hpp"

#include "CityViewInternal.hpp"
#include "PlanWays.hpp"

namespace mechapunk {
namespace {

constexpr float kRobotSpread = 3.0F * kS;

// Game minutes a robot takes to walk between its sofa and its bed.
constexpr double kHomeWalkMinutes = 0.5;

}  // namespace

const CityView::RoomWays* CityView::WaysOf(sim::EntityId room) {
    if (!room.IsValid()) {
        return nullptr;
    }
    if (const auto cached = roomWays_.find(room.value); cached != roomWays_.end()) {
        return &cached->second;
    }
    const auto ref = rooms_.Find(room);
    if (!ref) {
        return nullptr;
    }
    const auto shape = shapes_.find(ref->building->id.value);
    if (shape == shapes_.end()) {
        return nullptr;
    }
    // The room's spots come from the kept plan cache (PlanOf patches them
    // from the unit's furniture, task S6 step S6c); the way runs over the
    // building's plan read the interior cutaway holds (task S6, step S6d),
    // the old plate way only for a room without a plan unit.
    const std::uint32_t floor = ref->room->floor;
    const FloorPlan& plan = PlanOf(ref->building->id, floor);
    const RoomPlan none;
    const RoomPlan* roomPlan = &none;
    for (const RoomPlan& candidate : plan.rooms) {
        if (candidate.room == room) {
            roomPlan = &candidate;
        }
    }
    // The building's plan read of this floor, when the open interior is its.
    const InteriorRead* read = nullptr;
    const LabFloorPlan* labFloor = nullptr;
    if (interior_ && interior_->building == ref->building->id.value &&
        floor < interior_->replan.floorRead.size()) {
        read = &interior_->replan.reads.at(interior_->replan.floorRead.at(floor));
        for (const LabFloorPlan& candidate : read->interior.floors) {
            if (candidate.floor == floor) {
                labFloor = &candidate;
            }
        }
    }
    const LabUnit* unit = nullptr;
    if (read != nullptr && labFloor != nullptr && HasPlanUnit(ref->room->kind) &&
        ref->room->unit < labFloor->units.size()) {
        unit = &labFloor->units.at(ref->room->unit);
    }
    const auto toWorld = [&](const std::vector<NavPoint>& points) {
        Walk walk;
        walk.reserve(points.size());
        for (const NavPoint& point : points) {
            walk.push_back(
                {.position = ToWorld(shape->second, point.floor, point.position),
                 .spread = 0.0F,
                 .building = point.outside ? sim::EntityId{} : ref->building->id,
                 .floor = point.floor});
        }
        return walk;
    };
    RoomWays ways{.home = roomPlan->home, .staffSpots = roomPlan->staffSpots};
    if (unit != nullptr) {
        for (const Spot& spot : roomPlan->spots) {
            ways.fromSpot.push_back(
                toWorld(WayOut(read->params, read->interior, floor, *unit, spot.position)));
        }
        ways.fromDoor =
            toWorld(WayOut(read->params, read->interior, floor, *unit, std::nullopt));
    } else {
        const CorePlace core = CoreOf(ref->building->style);
        for (std::size_t spot = 0; spot < roomPlan->spots.size(); ++spot) {
            ways.fromSpot.push_back(toWorld(WayOut(*roomPlan, spot, floor, core)));
        }
        ways.fromDoor = toWorld(WayOut(*roomPlan, roomPlan->spots.size(), floor, core));
    }
    return &roomWays_.emplace(room.value, std::move(ways)).first->second;
}

std::size_t CityView::SpotFor(sim::EntityId robot, sim::EntityId room, bool home,
                              std::size_t count, double tick, std::size_t staffSpots,
                              bool staff) const {
    if (count == 0) {
        return 0;
    }
    // Guests use the first spots, staff the last staffSpots.
    const auto [first, last] = SpotRange(count, staffSpots, staff);
    if (home) {
        // Each resident has its own bed and seat, in the order of their ids.
        const double minute = std::fmod(tick, static_cast<double>(sim::kMinutesPerDay));
        const bool night = minute >= kBedtime || minute < kWakeUp;
        const auto found = residentIndex_.find(robot.value);
        const std::size_t resident = found != residentIndex_.end() ? found->second : 0;
        return std::min<std::size_t>((2 * resident) + (night ? 0 : 1), count - 1);
    }
    if (const auto found = assignedSpots_.find(robot.value);
        found != assignedSpots_.end() && found->second.room == room &&
        found->second.spot >= first && found->second.spot < last) {
        return found->second.spot;
    }
    return first + (static_cast<std::size_t>((robot.value * 2654435761ULL) >> 11U) % (last - first));
}

std::pair<std::size_t, std::size_t> CityView::SpotRange(std::size_t count,
                                                        std::size_t staffSpots, bool staff) {
    if (staffSpots == 0 || staffSpots >= count) {
        return {0, count};
    }
    return staff ? std::pair{count - staffSpots, count}
                 : std::pair{std::size_t{0}, count - staffSpots};
}

void CityView::AssignSpots(const WorldFrame& frame, const FloorPlan& plan) {
    // Robots in a room or heading to it, earliest arrival first.
    std::unordered_map<std::uint64_t, std::vector<std::pair<sim::Tick, std::uint64_t>>>
        visitors;
    std::unordered_map<std::uint64_t, std::size_t> spotCounts;
    std::unordered_map<std::uint64_t, std::size_t> staffCounts;
    for (const RoomPlan& room : plan.rooms) {
        if (!room.home && !room.spots.empty()) {
            visitors[room.room.value];
            spotCounts[room.room.value] = room.spots.size();
            staffCounts[room.room.value] = room.staffSpots;
        }
    }
    // Robots at, or on their way to, the venue they work at.
    std::unordered_set<std::uint64_t> staff;
    for (const RobotFrame& robot : frame.robots) {
        if (robot.workspace.IsValid() &&
            (robot.workspace == robot.location || robot.workspace == robot.destination)) {
            staff.insert(robot.id.value);
        }
    }
    std::unordered_map<std::uint64_t, AssignedSpot> next;
    for (const RobotFrame& robot : frame.robots) {
        const bool walking = robot.activity == sim::RobotActivity::Walking;
        const sim::EntityId room = walking ? robot.destination : robot.location;
        if (const auto found = visitors.find(room.value); found != visitors.end()) {
            found->second.emplace_back(robot.arrivesAt, robot.id.value);
        }
        // A robot on its way out keeps the spot it left from.
        if (walking) {
            if (const auto kept = assignedSpots_.find(robot.id.value);
                kept != assignedSpots_.end() && kept->second.room == robot.location) {
                next[robot.id.value] = kept->second;
            }
        }
    }
    for (auto& [roomValue, robots] : visitors) {
        std::ranges::sort(robots);
        const std::size_t count = spotCounts.at(roomValue);
        const sim::EntityId room{roomValue};
        std::vector<bool> taken(count, false);
        std::vector<std::uint64_t> newcomers;
        const std::size_t staffSpots = staffCounts.at(roomValue);
        // Robots keep the spots they already had.
        for (const auto& [arrives, id] : robots) {
            const auto had = assignedSpots_.find(id);
            const auto [first, last] = SpotRange(count, staffSpots, staff.contains(id));
            if (had != assignedSpots_.end() && had->second.room == room &&
                had->second.spot >= first && had->second.spot < last &&
                !taken[had->second.spot]) {
                taken[had->second.spot] = true;
                next[id] = had->second;
            } else {
                newcomers.push_back(id);
            }
        }
        // Newcomers take their favourite free spot, or the next free one.
        for (const std::uint64_t id : newcomers) {
            const auto [first, last] = SpotRange(count, staffSpots, staff.contains(id));
            const std::size_t range = last - first;
            const std::size_t favourite =
                static_cast<std::size_t>((id * 2654435761ULL) >> 11U) % range;
            std::size_t spot = first + favourite;
            for (std::size_t step = 0; step < range; ++step) {
                const std::size_t candidate = first + ((favourite + step) % range);
                if (!taken[candidate]) {
                    spot = candidate;
                    break;
                }
            }
            if (spot < count) {
                taken[spot] = true;
            }
            next[id] = {.room = room, .spot = spot};
        }
    }
    assignedSpots_ = std::move(next);
}

void CityView::SubmitFloorRobots(RenderQueue& queue, const WorldFrame& frame,
                                 double renderTick, const Selection& selection,
                                 const BuildingShape& shape, std::uint32_t current,
                                 const FloorPlan& plan) {
    // Robots inside, in id order per room.
    std::map<std::uint64_t, std::vector<sim::EntityId>> occupants;
    for (const RobotFrame& robot : frame.robots) {
        // Drivers out on the line are not in their crew room.
        if (robot.activity != sim::RobotActivity::Walking && !DriverAway(robot, renderTick)) {
            occupants[robot.location.value].push_back(robot.id);
        }
    }
    const double minute = std::fmod(renderTick, static_cast<double>(sim::kMinutesPerDay));
    const float yawOffset = shape.turned ? 180.0F : 0.0F;
    for (const RoomPlan& room : plan.rooms) {
        const auto inside = occupants.find(room.room.value);
        if (inside == occupants.end() || room.spots.empty()) {
            continue;
        }
        // At bedtime robots at home walk from the sofa to the bed, and back
        // when they get up.
        const auto homeWalk = [&](sim::EntityId robot) -> std::optional<std::pair<vec3, vec3>> {
            const auto found = residentIndex_.find(robot.value);
            const std::size_t bed = 2 * (found != residentIndex_.end() ? found->second : 0);
            if (!room.home || room.spots.size() < bed + 2) {
                return std::nullopt;
            }
            double since = minute - kBedtime;
            std::size_t from = bed + 1;
            std::size_t to = bed;
            if (since < 0.0 || since >= kHomeWalkMinutes) {
                since = minute - kWakeUp;
                std::swap(from, to);
            }
            if (since < 0.0 || since >= kHomeWalkMinutes) {
                return std::nullopt;
            }
            // Back out of one spot the way the robot came in, and into the
            // other the same way.
            const Spot& first = room.spots[from];
            const Spot& second = room.spots[to];
            std::vector<vec3> points{first.position};
            points.insert(points.end(), first.approach.rbegin(), first.approach.rend());
            points.insert(points.end(), second.approach.begin(), second.approach.end());
            points.push_back(second.position);
            float length = 0.0F;
            for (std::size_t index = 1; index < points.size(); ++index) {
                length += glm::distance(points[index - 1], points[index]);
            }
            float remaining = static_cast<float>(since / kHomeWalkMinutes) * length;
            for (std::size_t index = 1; index < points.size(); ++index) {
                const float step = glm::distance(points[index - 1], points[index]);
                if (remaining <= step && step > 0.0F) {
                    const vec3 a = ToWorld(shape, current, points[index - 1]);
                    const vec3 b = ToWorld(shape, current, points[index]);
                    return std::pair{glm::mix(a, b, remaining / step), glm::normalize(b - a)};
                }
                remaining -= step;
            }
            return std::nullopt;
        };
        for (std::size_t index = 0; index < inside->second.size(); ++index) {
            const sim::EntityId robot = inside->second[index];
            const RobotFrame* robotFrame = SimulationHost::FindRobot(frame, robot);
            if (const auto walking = homeWalk(robot)) {
                const bool selected = robot == selection.robot;
                const auto [origin, direction] = *walking;
                const float phase =
                    static_cast<float>(renderTick * 75.0 / 0.75) * std::numbers::pi_v<float>;
                SubmitModel(queue,
                            RobotFigure(Pose::Walking, phase,
                                        selected ? kSelected : Accent(robot, robotFrame ? robotFrame->gangColor : 0),
                                        robotFrame ? FigureBodyOf(*robotFrame, frame.settings.body) : FigureBody{}),
                            origin, glm::degrees(std::atan2(direction.x, direction.z)),
                            0.0F, vec3(1.0F), kS);
                robotMarkers_.push_back({.id = robot,
                                         .position = origin + vec3{0.0F, 0.9F * kS, 0.0F},
                                         .radius = 0.6F * kS});
                continue;
            }
            const bool working = robotFrame != nullptr && robotFrame->workspace == room.room;
            const Spot& spot = room.spots.at(SpotFor(robot, room.room, room.home,
                                                     room.spots.size(), renderTick,
                                                     room.staffSpots, working));
            const bool selected = robot == selection.robot;
            const bool lying = spot.pose == Pose::Lying;
            const vec3 origin = ToWorld(shape, current, spot.position);
            SubmitModel(queue,
                        RobotFigure(lying ? Pose::Standing : spot.pose, 0.0F,
                                    selected ? kSelected : Accent(robot, robotFrame ? robotFrame->gangColor : 0),
                                    robotFrame ? FigureBodyOf(*robotFrame, frame.settings.body) : FigureBody{}),
                        origin, spot.yawDegrees + yawOffset, lying ? -90.0F : 0.0F,
                        vec3(1.0F), kS);
            if (spot.item) {
                SubmitModel(queue, Prop(spot.item->kind),
                            ToWorld(shape, current, spot.item->position),
                            spot.item->yawDegrees + yawOffset, 0.0F, spot.item->tint, kS);
            }
            robotMarkers_.push_back(
                {.id = robot,
                 .position = origin + vec3{0.0F, (lying ? 0.2F : 0.9F) * kS, 0.0F},
                 .radius = 0.6F * kS});
        }
    }
}

std::optional<vec3> CityView::DrawnRobotPosition(sim::EntityId robot) const {
    for (const Marker& marker : robotMarkers_) {
        if (marker.id == robot) {
            return marker.position;
        }
    }
    return std::nullopt;
}

std::optional<CityView::Placement> CityView::RobotPosition(const RobotFrame& robot,
                                                           double renderTick) {
    walk_.clear();
    // Drivers on shift go their own way: to the platform, the cab and back.
    if (driverRank_.contains(robot.id.value)) {
        return DriverPlacement(robot, renderTick);
    }
    // A robot whose trip the simulation planned walks the steps it saved for
    // it: stairs, streets, platforms, cars and doors all come from the route
    // (task O, step O3c2c).
    if (const auto place = FollowRoute(robot, renderTick)) {
        return place;
    }
    // Without saved steps, a walk from before routes existed: from the
    // robot's spot in the room it left, along the street route to the
    // building it is going to, and on to the spot it will take there.
    const auto street = [&](const std::vector<vec3>& points, bool reversed) {
        const auto add = [&](vec3 point) {
            walk_.push_back({.position = point + vec3{0.0F, kStreetHeight, 0.0F},
                             .spread = 1.0F,
                             .building = {},
                             .floor = 0});
        };
        if (reversed) {
            std::ranges::for_each(points.rbegin(), points.rend(), add);
        } else {
            std::ranges::for_each(points, add);
        }
    };
    const auto exact = [&](vec3 point) {
        walk_.push_back({.position = point, .spread = 0.0F, .building = {}, .floor = 0});
    };
    if (const RoomWays* ways = WaysOf(robot.location)) {
        const std::size_t spot =
            SpotFor(robot.id, robot.location, ways->home, ways->fromSpot.size(),
                    static_cast<double>(robot.departedAt), ways->staffSpots,
                    robot.workspace == robot.location);
        const Walk& way = ways->fromSpot.empty() ? ways->fromDoor : ways->fromSpot[spot];
        walk_.insert(walk_.end(), way.begin(), way.end());
    } else if (const auto shape = shapes_.find(robot.from.value);
               shape != shapes_.end()) {
        exact(shape->second.center);
    }
    street(Route(robot.from, robot.to), false);
    if (const RoomWays* ways = WaysOf(robot.destination)) {
        const std::size_t spot =
            SpotFor(robot.id, robot.destination, ways->home, ways->fromSpot.size(),
                    static_cast<double>(robot.arrivesAt), ways->staffSpots,
                    robot.workspace == robot.destination);
        const Walk& way = ways->fromSpot.empty() ? ways->fromDoor : ways->fromSpot[spot];
        walk_.insert(walk_.end(), way.rbegin(), way.rend());
    } else if (const auto shape = shapes_.find(robot.to.value);
               shape != shapes_.end()) {
        exact(shape->second.center);
    }
    return FollowWalk(robot, static_cast<double>(robot.departedAt),
                      static_cast<double>(robot.arrivesAt), renderTick, false);
}

std::optional<CityView::Placement> CityView::FollowWalk(const RobotFrame& robot, double start,
                                                        double end, double renderTick,
                                                        bool boarding) const {
    if (walk_.empty()) {
        return std::nullopt;
    }

    // Spread robots sharing a street so they do not overlap exactly.
    const std::uint64_t hash = robot.id.value * 2654435761ULL;
    const vec3 spread{
        ((static_cast<float>(hash & 0xFFU) / 255.0F) - 0.5F) * kRobotSpread, 0.0F,
        ((static_cast<float>((hash >> 8U) & 0xFFU) / 255.0F) - 0.5F) * kRobotSpread};
    const auto at = [&](const WalkPoint& a, const WalkPoint& b, float t) {
        const bool indoors = a.building.IsValid() && a.building == b.building;
        const vec3 segment = b.position - a.position;
        const float length = glm::length(segment);
        return Placement{
            .position = glm::mix(a.position, b.position, t) +
                        (spread * glm::mix(a.spread, b.spread, t)),
            .direction = length > 0.0F ? segment / length : vec3{0.0F, 0.0F, 1.0F},
            .building = indoors ? a.building : sim::EntityId{},
            .floor = std::min(a.floor, b.floor),
            .aboard = boarding};
    };
    if (walk_.size() < 2) {
        return at(walk_.front(), walk_.front(), 0.0F);
    }
    const double duration = end - start;
    const double progress =
        duration > 0.0 ? std::clamp((renderTick - start) / duration, 0.0, 1.0) : 1.0;
    float total = 0.0F;
    for (std::size_t index = 1; index < walk_.size(); ++index) {
        total += glm::distance(walk_[index - 1].position, walk_[index].position);
    }
    float remaining = static_cast<float>(progress) * total;
    for (std::size_t index = 1; index < walk_.size(); ++index) {
        const float length =
            glm::distance(walk_[index - 1].position, walk_[index].position);
        if (remaining <= length && length > 0.0F) {
            return at(walk_[index - 1], walk_[index], remaining / length);
        }
        remaining -= length;
    }
    return at(walk_[walk_.size() - 2], walk_.back(), 1.0F);
}

}  // namespace mechapunk
