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
#include "RobotCast.hpp"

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
    if (ref->room->kind == sim::RoomKind::Square) {
        return &roomWays_.emplace(room.value, SquareWays(*ref->building)).first->second;
    }
    const auto shape = shapes_.find(ref->building->id.value);
    if (shape == shapes_.end()) {
        return nullptr;
    }
    // The room's spots and its unit come from the floor's rooms read off the
    // building's re-plan (`RoomsOn`; the open building's has the furniture
    // the spots stand on, another's none, so its ways start at the door), and
    // the way runs over that re-plan (task S6, steps S6d and S6f): out of the
    // room's unit, or from its floor's core where no unit is left for it.
    const std::uint32_t floor = ref->room->floor;
    const InteriorReplan& replan = ReplanOf(*ref->building);
    const std::vector<RoomPlan>& rooms = RoomsOn(ref->building->id, floor);
    const RoomPlan none;
    const RoomPlan* roomPlan = &none;
    for (const RoomPlan& candidate : rooms) {
        if (candidate.room == room) {
            roomPlan = &candidate;
        }
    }
    const auto toWorld = [&](const std::vector<NavPoint>& points) {
        Walk walk;
        walk.reserve(points.size());
        for (const NavPoint& point : points) {
            walk.push_back(
                {.position = ToWorld(shape->second, point.floor, point.position),
                 .spread = 0.0F,
                 .building = point.outside ? sim::EntityId{} : ref->building->id,
                 .floor = point.floor,
                 .steps = point.steps});
        }
        return walk;
    };
    RoomWays ways{.home = roomPlan->home, .staffSpots = roomPlan->staffSpots};
    for (std::size_t spot = 0; spot < roomPlan->spots.size(); ++spot) {
        ways.fromSpot.push_back(toWorld(WayOutOf(replan, floor, *roomPlan, spot)));
    }
    ways.fromDoor = toWorld(WayOutOf(replan, floor, *roomPlan, roomPlan->spots.size()));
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
    if (const auto found = spots_.Find(robot.value, room); found && *found < count) {
        return *found;
    }
    return first + (static_cast<std::size_t>((robot.value * 2654435761ULL) >> 11U) % (last - first));
}

void CityView::SubmitFloorRobots(RenderQueue& queue, const WorldFrame& frame,
                                 double renderTick, const Selection& selection,
                                 const BuildingShape& shape, std::uint32_t current,
                                 const std::vector<RoomPlan>& rooms) {
    // Robots inside, in id order per room.
    std::map<std::uint64_t, std::vector<sim::EntityId>> occupants;
    for (const RobotFrame& robot : frame.robots) {
        // Drivers out on the line are not in their crew room.
        if (robot.activity != sim::RobotActivity::Walking && !DriverAway(robot, renderTick)) {
            occupants[robot.location.value].push_back(robot.id);
        }
    }
    const double minute = std::fmod(renderTick, static_cast<double>(sim::kMinutesPerDay));
    // The spot's yaw is a plan-space angle; the building's facing turns it
    // into the world's (ShapeYawDegrees, task X decision 6).
    // REQ-168
    const float yawOffset = ShapeYawDegrees(shape);
    for (const RoomPlan& room : rooms) {
        const auto inside = occupants.find(room.room.value);
        if (inside == occupants.end() || room.spots.empty()) {
            continue;
        }
        const sim::Building* building = city_.FindBuilding(selection.building);
        const bool bar = building != nullptr && std::ranges::any_of(building->rooms, [&](const sim::Room& each) {
            return each.id == room.room && each.kind == sim::RoomKind::Bar;
        });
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
            if (first.position == second.position) {
                return std::nullopt;  // No bed: it sleeps where it sits.
            }
            std::vector<vec3> points{first.position};
            points.insert(points.end(), first.approach.rbegin(), first.approach.rend());
            points.insert(points.end(), second.approach.begin(), second.approach.end());
            points.push_back(second.position);
            float length = 0.0F;
            for (std::size_t index = 1; index < points.size(); ++index) {
                length += glm::distance(points[index - 1], points[index]);
            }
            if (robot == selection.robot) {
                selectedSpeed_ = length / kHomeWalkMinutes;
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
                const float yaw =
                    glm::degrees(std::atan2(direction.x, direction.z));
                // REQ-282
                if (cast != nullptr) {
                    cast->Add(robot.value, RobotAct::Walking, origin, yaw, kS, selected,
                              robotFrame != nullptr ? OutfitOf(*robotFrame) : RobotOutfit{});
                }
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
            // REQ-282
            const RobotAct act = lying                       ? RobotAct::Lying
                                 : spot.pose == Pose::Sitting ? RobotAct::Sitting
                                                              : RobotAct::Standing;
            if (cast != nullptr) {
                RobotOutfit outfit = robotFrame != nullptr ? OutfitOf(*robotFrame) : RobotOutfit{};
                outfit.raised = spot.position.y;
                // REQ-366 REQ-367 REQ-368
                if (robotFrame != nullptr && !lying) {
                    outfit.task = TaskOf(room.home ? RobotTask::None : spot.task, working && robotFrame->activity == sim::RobotActivity::Working,
                                         robotFrame->activity == sim::RobotActivity::Visiting,
                                         act == RobotAct::Standing, bar, minute, robot.value);
                    outfit.leavesAt = static_cast<double>(robotFrame->nextActionAt);
                    if (room.home && minute < kBedtime) {
                        outfit.leavesAt = std::min(outfit.leavesAt, renderTick - minute + kBedtime);
                    }
                }
                cast->Add(robot.value, act, origin, spot.yawDegrees + yawOffset, kS, selected, outfit);
            }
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

// REQ-340
std::optional<FloorPlace> CityView::PlaceOf(const RobotFrame& robot, double renderTick) {
    const bool walking = robot.activity == sim::RobotActivity::Walking;
    if (walking || driverRank_.contains(robot.id.value)) {
        if (const auto placed = RobotPosition(robot, renderTick)) {
            return FloorPlace{.building = placed->building, .floor = placed->building.IsValid() ? placed->floor : 0U};
        }
        if (walking) {
            return std::nullopt;
        }
    }
    if (const auto room = rooms_.Find(robot.location)) {
        return FloorPlace{.building = room->building->id, .floor = room->room->floor};
    }
    return std::nullopt;
}

// REQ-346
double CityView::SpeedOf(const RobotFrame& robot, double renderTick) {
    if (robot.activity != sim::RobotActivity::Walking && !driverRank_.contains(robot.id.value)) {
        return 0.0;
    }
    const auto now = RobotPosition(robot, renderTick);
    if (!now || now->speed > 0.0F || !now->aboard) {
        return now ? now->speed / kS : 0.0;
    }
    // Carried by a train.
    const auto before = RobotPosition(robot, renderTick - kSpeedMinutes);
    const auto after = RobotPosition(robot, renderTick + kSpeedMinutes);
    return before && after ? glm::distance(before->position, after->position) / (kS * 2.0 * kSpeedMinutes) : 0.0;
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
                                                        bool boarding) {
    if (walk_.empty()) {
        return std::nullopt;
    }
    // Past a ramp or the stairs of the metro below ground on the pavement.
    // REQ-315
    KeepToPavements(underground_, walk_);

    // Spread robots sharing a street so they do not overlap exactly.
    const std::uint64_t hash = robot.id.value * 2654435761ULL;
    const vec3 spread{
        ((static_cast<float>(hash & 0xFFU) / 255.0F) - 0.5F) * kRobotSpread, 0.0F,
        ((static_cast<float>((hash >> 8U) & 0xFFU) / 255.0F) - 0.5F) * kRobotSpread};
    const auto at = [&](const WalkPoint& a, const WalkPoint& b, float t) {
        const bool indoors = a.building.IsValid() && a.building == b.building;
        const vec3 segment = b.position - a.position;
        const float length = glm::length(segment);
        // Steps nobody counted, as in the central station, are as high as those
        // of the buildings.
        // REQ-352
        constexpr float kStepMeters = 0.18F;
        constexpr float kLeastClimb = 0.5F * kS;
        float from = a.steps;
        float to = b.steps;
        if ((from < 0.0F || to < 0.0F) && std::abs(segment.y) > kLeastClimb &&
            std::abs(segment.y) > 0.35F * glm::length(vec3{segment.x, 0.0F, segment.z})) {
            from = a.position.y / (kStepMeters * kS);
            to = b.position.y / (kStepMeters * kS);
        }
        const bool climbs = a.steps >= 0.0F && b.steps >= 0.0F ? from != to : from != a.steps;
        return Placement{
            .position = glm::mix(a.position, b.position, t) +
                        (spread * glm::mix(a.spread, b.spread, t)),
            .direction = length > 0.0F ? segment / length : vec3{0.0F, 0.0F, 1.0F},
            .building = indoors ? a.building : sim::EntityId{},
            .floor = FloorBetween(a.floor, b.floor, t),
            .aboard = boarding,
            .climb = !climbs ? 0 : to > from ? 1 : -1,
            .steps = climbs ? glm::mix(from, to, t) : 0.0F};
    };
    const auto moving = [](Placement placed, float speed) {
        placed.speed = speed;
        return placed;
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
    const bool under = renderTick >= start && renderTick < end;
    const float speed = under ? total / static_cast<float>(duration) : 0.0F;
    float remaining = static_cast<float>(progress) * total;
    for (std::size_t index = 1; index < walk_.size(); ++index) {
        const float length =
            glm::distance(walk_[index - 1].position, walk_[index].position);
        if (remaining <= length && length > 0.0F) {
            return moving(at(walk_[index - 1], walk_[index], remaining / length), speed);
        }
        remaining -= length;
    }
    return moving(at(walk_[walk_.size() - 2], walk_.back(), 1.0F), speed);
}

}  // namespace mechapunk
