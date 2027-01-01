// Metro drivers on shift: their plan for the shift, the walk to the platform,
// the cab, and the walk back.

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
#include "RouteWalks.hpp"
#include "Sockets.hpp"

namespace mechapunk {
namespace {

// A driver's place at the driving end of its train, from the train's middle:
// the cab's seat of the car there (task T, step T4).
// REQ-159
constexpr float kCabMeters = kCarOffsets.back() + kCabSeatMeters;

// Crew room to platform and back, and how early a driver is on the platform.
constexpr double kDriverWalkMinutes = sim::kCrewWalkMinutes;

constexpr double kDriverEarlyMinutes = 1.0;

}  // namespace

std::optional<std::uint32_t> CityView::CrewLineOf(sim::EntityId crewRoom) const {
    if (crewLines_.empty()) {
        // A depot's crew rooms drive its line, as the simulation matches
        // them (sim::LineDepots).
        std::vector<bool> taken(metro_.Lines().size(), false);
        const std::vector<sim::EntityId> depots = sim::LineDepots(city_, metro_);
        for (std::uint32_t line = 0; line < depots.size(); ++line) {
            if (const sim::Building* depot =
                    depots[line].IsValid() ? city_.FindBuilding(depots[line]) : nullptr) {
                taken[line] = true;
                for (const sim::Room& room : depot->rooms) {
                    crewLines_.emplace(room.id.value, line);
                }
            }
        }
        // A town's crew room (task K, step K12) is an empty unit near its line's
        // first station rather than a depot on it: each one left takes the
        // nearest line that has none, the lower line among equals.
        for (const sim::Building& building : city_.buildings) {
            for (const sim::Room& room : building.rooms) {
                if (room.kind != sim::RoomKind::CrewRoom || crewLines_.contains(room.id.value)) {
                    continue;
                }
                const sim::CityNode& at = city_.nodes.at(building.entrance.value);
                std::optional<std::uint32_t> best;
                std::int64_t bestDistance = 0;
                for (std::uint32_t line = 0; line < metro_.Lines().size(); ++line) {
                    if (taken[line]) {
                        continue;
                    }
                    const sim::CityNode& first = city_.nodes.at(
                        city_.stations.at(metro_.Lines()[line].stations.front()).node.value);
                    const std::int64_t dx = at.x - first.x;
                    const std::int64_t dz = at.z - first.z;
                    const std::int64_t distance = (dx * dx) + (dz * dz);
                    if (!best || distance < bestDistance) {
                        best = line;
                        bestDistance = distance;
                    }
                }
                if (best) {
                    taken[*best] = true;
                    crewLines_.emplace(room.id.value, *best);
                }
            }
        }
        crewLines_.emplace(0, 0);  // Built: never search again.
    }
    const auto found = crewLines_.find(crewRoom.value);
    if (found == crewLines_.end() || !crewRoom.IsValid()) {
        return std::nullopt;
    }
    return found->second;
}

std::optional<DriverPlan> CityView::PlanDriver(const RobotFrame& robot) const {
    const auto rank = driverRank_.find(robot.id.value);
    if (rank == driverRank_.end()) {
        return std::nullopt;
    }
    const auto crew = rooms_.Find(robot.workspace);
    const auto line = CrewLineOf(robot.workspace);
    if (!crew || !line) {
        return std::nullopt;
    }
    // In the crew room from clocking in, or from the shift's start if early.
    const double clockIn = static_cast<double>(std::max(robot.shiftStartsAt, robot.arrivesAt));
    if (const auto cached = driverPlans_.find(robot.id.value);
        cached != driverPlans_.end() && cached->second.clockIn == clockIn &&
        cached->second.rank == rank->second) {
        return cached->second.plan;
    }
    std::optional<DriverPlan> plan;
    const sim::MetroLine& metro = metro_.Lines().at(*line);
    const double shiftEnd =
        static_cast<double>(robot.shiftStartsAt) + sim::JobShift(*crew, robot.id).lengthMinutes;
    // The next crew's start: the shifts overlap, so this driver drives on
    // until the next crew's driver of the same rank takes the train over at
    // the first stop it can reach.
    double nextStart = shiftEnd;
    if (const sim::StaffRules* rules = sim::FindStaffRules(sim::RoomKind::CrewRoom)) {
        const auto day = static_cast<double>(sim::StartOfDay(robot.shiftStartsAt));
        for (const double from : {day, day + static_cast<double>(sim::kMinutesPerDay)}) {
            for (std::uint32_t slot = 0; slot < rules->shifts; ++slot) {
                const double start = from + rules->shiftStarts.at(slot);
                if (start > static_cast<double>(robot.shiftStartsAt)) {
                    nextStart = std::min(nextStart, start);
                }
            }
        }
    }
    // One driver to a train, the rank-th driver of a shift the line's
    // rank-th train; the rest of the shift stand by in the room.
    if (rank->second < metro.trains) {
        const auto run = metro_.PlanDriverRun(*line, rank->second, clockIn + kDriverWalkMinutes,
                                              nextStart + kDriverWalkMinutes,
                                              shiftEnd - kDriverWalkMinutes - sim::kDwellMinutes);
        if (run) {
            // Out of the room in time to be on the platform a little before
            // the doors open; back in it before the shift ends.
            double leaves = std::max(clockIn, run->boards - kDriverEarlyMinutes - kDriverWalkMinutes);
            // The day's first run of its train starts in the depot's shed, and
            // its last ends there: the driver takes the train out and puts it
            // away, walking between the crew room and the cab, when the shift
            // leaves time for it.
            double fromShed = -1.0;
            double intoShed = -1.0;
            const auto phaseAt = [&](double time) {
                return metro_.TrainAt(*line, run->train, time).phase;
            };
            const double out = run->boards - sim::kDepotMinutes;
            if (phaseAt(out + (sim::kDepotMinutes * 0.5)) == sim::TrainState::Phase::LeavingDepot &&
                std::max(clockIn, out - kDriverEarlyMinutes - kDriverWalkMinutes) + kDriverWalkMinutes <= out) {
                fromShed = out;
                leaves = std::max(clockIn, out - kDriverEarlyMinutes - kDriverWalkMinutes);
            }
            const double home = run->alights + sim::kDwellMinutes;
            if (phaseAt(home + (sim::kDepotMinutes * 0.5)) == sim::TrainState::Phase::EnteringDepot &&
                home + sim::kDepotMinutes + kDriverWalkMinutes <= shiftEnd) {
                intoShed = home + sim::kDepotMinutes;
            }
            plan = DriverPlan{.line = *line,
                              .station = metro.stations.front(),
                              .platform = city_.lines.at(*line).stops.front().platform,
                              .room = robot.workspace,
                              .building = crew->building->id,
                              .leaves = leaves,
                              .onPlatform = leaves + kDriverWalkMinutes,
                              .run = *run,
                              .back = (intoShed >= 0.0 ? intoShed : run->alights + sim::kDwellMinutes) +
                                      kDriverWalkMinutes,
                              .fromShed = fromShed,
                              .intoShed = intoShed};
        }
    }
    driverPlans_[robot.id.value] = {.clockIn = clockIn, .rank = rank->second, .plan = plan};
    return plan;
}

bool CityView::DriverAway(const RobotFrame& robot, double renderTick) const {
    const auto plan = PlanDriver(robot);
    return plan && renderTick >= plan->leaves && renderTick < plan->back;
}

// REQ-343
sim::EntityId CityView::DriverOf(const TrainCar& car, const WorldFrame& frame) const {
    for (const RobotFrame& robot : frame.robots) {
        if (!driverRank_.contains(robot.id.value)) {
            continue;
        }
        const auto plan = PlanDriver(robot);
        if (!plan || plan->line != car.line || plan->run.train != car.train) {
            continue;
        }
        // As DriverPlacement walks it into the cab and out of it.
        const double in = plan->fromShed >= 0.0 ? plan->onPlatform : plan->run.boards;
        const double out = plan->intoShed >= 0.0 ? plan->intoShed : plan->run.alights + sim::kDwellMinutes;
        if (drawnTick_ >= in && drawnTick_ < out) {
            return robot.id;
        }
    }
    return {};
}

vec3 CityView::CabOf(std::uint32_t line, const sim::TrainState& state) const {
    // Standing at the driving end, which moves to the other end while the
    // train reverses: the driver walks through it.
    // A cab socket in each end car, on its floor: the driver tilts and turns
    // with the car, never off it.
    (void)line;
    const TrainPose pose = TrainPoseOf(state);
    const float beyond = kCabMeters - kCarOffsets.back();
    const PropFrame front{.origin = pose.cars[1].position, .forward = pose.cars[1].forward};
    const PropFrame back{.origin = pose.cars[0].position, .forward = pose.cars[0].forward};
    const vec3 ahead = front.At({0.0F, kCarFloorMeters, beyond}, kS);
    const vec3 behind = back.At({0.0F, kCarFloorMeters, -beyond}, kS);
    return glm::mix(behind, ahead, static_cast<float>((std::clamp(state.cabAhead, -1.0, 1.0) + 1.0) * 0.5));
}

std::optional<CityView::Placement> CityView::DriverPlacement(const RobotFrame& robot,
                                                             double renderTick) {
    // Nothing while the driver is in the crew room: it is drawn there.
    const auto plan = PlanDriver(robot);
    if (!plan || renderTick < plan->leaves || renderTick >= plan->back) {
        return std::nullopt;
    }
    walk_.clear();
    const vec3 platform = PlatformSpot(robot.id, plan->platform);
    const std::vector<vec3>& route = StationRoute(plan->building, plan->station);
    const Stairs stairs = StairsOf(
        plan->platform, NearerEnd(plan->platform, route.size() >= 2 ? route[route.size() - 2]
                                                                     : NodePosition(city_.stations.at(plan->station).node)));
    const auto exact = [&](vec3 point) {
        walk_.push_back({.position = point, .spread = 0.0F, .building = {}, .floor = 0});
    };
    // From the driver's place in the crew room, out of the depot and up to
    // the platform; the way back is the same, reversed.
    const auto toPlatform = [&] {
        if (const RoomWays* ways = WaysOf(plan->room)) {
            const std::size_t spot =
                SpotFor(robot.id, plan->room, ways->home, ways->fromSpot.size(), plan->leaves,
                        ways->staffSpots, true);
            const Walk& way = ways->fromSpot.empty() ? ways->fromDoor : ways->fromSpot[spot];
            walk_.insert(walk_.end(), way.begin(), way.end());
        }
        for (const vec3 point : StationRoute(plan->building, plan->station)) {
            walk_.push_back({.position = point + vec3{0.0F, kStreetHeight, 0.0F},
                             .spread = 1.0F,
                             .building = {},
                             .floor = 0});
        }
        route_detail::PushStairs(walk_, stairs, true);
        exact(platform);
    };
    // Through the front door of the train standing at the platform, to the cab.
    const auto cabWay = [&](double standing) {
        const sim::TrainState state = metro_.TrainAt(plan->line, plan->run.train, standing);
        const TrainPose train = TrainPoseOf(state);
        const vec3 right = RightOf(train.forward);
        const float toward = glm::dot(platform - train.position, right) >= 0.0F ? 1.0F : -1.0F;
        const vec3 door = train.position + (train.forward * (kCarOffsets.back() * kS));
        const vec3 floor{0.0F, kCarFloorMeters * kS, 0.0F};
        exact(door + (right * (toward * kDoorOutsideMeters * kS)) + floor);
        exact(door + (right * (toward * kDoorInsideMeters * kS)) + floor);
        exact(CabOf(plan->line, state));
    };
    const sim::DriverRun& run = plan->run;
    // In the cab of a train in or out of the shed: from the crew room up to
    // the roof and along the siding to its cab, or back the same way.
    const auto toShed = [&](double inShed) {
        if (const RoomWays* ways = WaysOf(plan->room)) {
            const Walk& way = ways->fromDoor;
            walk_.insert(walk_.end(), way.begin(), way.end());
        }
        const vec3 cab = CabOf(plan->line, metro_.TrainAt(plan->line, run.train, inShed));
        exact(vec3{cab.x, kStreetHeight, cab.z});
        exact(cab);
    };
    const auto driving = [&](double time) {
        const sim::TrainState state = metro_.TrainAt(plan->line, run.train, time);
        const vec3 forward = TrainPoseOf(state).forward;
        // Turning in a tail, once the train has stopped: up out of the seat
        // and walking back through the train to the other cab, facing the
        // way it walks; seated again there once the train is turned.
        if (!state.turned && state.cabAhead < 1.0) {
            // It stands while the train brakes, then goes from cab to cab.
            sim::TrainState from = state;
            sim::TrainState to = state;
            from.cabAhead = 1.0;
            to.cabAhead = -1.0;
            const double before = metro_.TrainAt(plan->line, run.train, time - kSpeedMinutes).cabAhead;
            const auto pace = static_cast<float>(std::abs(state.cabAhead - before) / (2.0 * kSpeedMinutes));
            return Placement{.position = CabOf(plan->line, state),
                             .direction = -forward,
                             .building = {},
                             .aboard = true,
                             .speed = glm::distance(CabOf(plan->line, from), CabOf(plan->line, to)) * pace};
        }
        return Placement{.position = CabOf(plan->line, state),
                         .direction = forward * (state.cabAhead >= 0.0 ? 1.0F : -1.0F),
                         .building = {},
                         .aboard = true,
                         .riding = true,
                         .seated = true};
    };
    if (plan->fromShed >= 0.0 && renderTick < run.alights) {
        if (renderTick < plan->onPlatform) {
            toShed(plan->fromShed - 0.01);
            return FollowWalk(robot, plan->leaves, plan->onPlatform, renderTick, false);
        }
        return driving(renderTick);  // Waits in the cab, takes the train out and on.
    }
    if (plan->intoShed >= 0.0 && renderTick >= run.alights) {
        if (renderTick < plan->intoShed) {
            return driving(renderTick);  // Puts the train away.
        }
        toShed(plan->intoShed + 0.01);
        std::ranges::reverse(walk_);
        return FollowWalk(robot, plan->intoShed, plan->back, renderTick, false);
    }
    if (renderTick < plan->onPlatform) {
        toPlatform();
        return FollowWalk(robot, plan->leaves, plan->onPlatform, renderTick, false);
    }
    if (renderTick < run.boards) {
        // Waiting on the platform, facing the track.
        return Placement{.position = platform,
                         .direction = -PlatformFrameOf(plan->platform).out,
                         .building = {}};
    }
    if (renderTick < run.departs) {
        exact(platform);
        cabWay(run.boards + 0.01);
        return FollowWalk(robot, run.boards, run.departs, renderTick, true);
    }
    if (renderTick < run.alights) {
        return driving(renderTick);  // In the cab every round trip until the handover.
    }
    const double off = run.alights + sim::kDwellMinutes;
    if (renderTick < off) {
        // Out of the cab while the train stands at the platform again.
        cabWay(run.alights + 0.01);
        std::ranges::reverse(walk_);
        exact(platform);
        return FollowWalk(robot, run.alights, off, renderTick, true);
    }
    toPlatform();
    std::ranges::reverse(walk_);
    return FollowWalk(robot, off, plan->back, renderTick, false);
}

}  // namespace mechapunk
