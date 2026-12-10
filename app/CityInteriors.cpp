// Drawing the open floor of a selected building: its re-planned kit pieces
// cut the way the lab cuts, the slab, the elevator cars, the lamps, the room
// tiles and the robots inside.

#include "CityView.hpp"
#include "Plates.hpp"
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
#include "mechapunk/sim/Elevators.hpp"
#include "mechapunk/sim/GameTime.hpp"
#include "mechapunk/sim/Random.hpp"
#include "mechapunk/sim/Venues.hpp"

#include "CityViewInternal.hpp"
#include "FurnitureSpots.hpp"
#include "PlanWays.hpp"

namespace mechapunk {
namespace {

constexpr float kGlassOpacity = 0.3F;

constexpr float kHighlightOpacity = 0.3F;

// Game minutes a robot takes to walk between its sofa and its bed.
constexpr double kHomeWalkMinutes = 0.5;

constexpr vec3 kToLetBoard{0.55F, 0.55F, 0.5F};

constexpr vec3 kWarmLamp{1.0F, 0.82F, 0.6F};

constexpr vec3 kCoolLamp{0.85F, 0.92F, 1.0F};

}  // namespace

vec3 CityView::ToWorld(const BuildingShape& shape, std::uint32_t floor,
                       vec3 meters) const {
    const vec3 local = shape.turned ? vec3{-meters.x, meters.y, -meters.z} : meters;
    return shape.center +
           vec3{0.0F,
                (static_cast<float>(floor) * kFloorHeight) + (kSlabMeters * kS),
                0.0F} +
           (local * kS);
}

const FloorPlan& CityView::PlanOf(sim::EntityId building, std::uint32_t floor) {
    const auto key = std::make_pair(building.value, floor);
    auto found = plans_.find(key);
    if (found == plans_.end()) {
        const sim::Building* source = city_.FindBuilding(building);
        found = plans_.emplace(key, source != nullptr ? PlanFloor(*source, floor)
                                                      : FloorPlan{})
                    .first;
        // A room's spots come from its unit's furniture on the re-planned
        // floor (task S6, step S6c), once that floor's read exists.
        if (source != nullptr && interior_ &&
            interior_->building == building.value) {
            PatchFloorSpots(found->second, *source, interior_->replan, floor);
        }
    }
    return found->second;
}

void CityView::ForEachPart(
    const PropModel& model, vec3 origin, float yawDegrees, float tiltDegrees,
    float scale,
    const std::function<void(const PropPart&, const Transform&)>& part) {
    const glm::mat4 base =
        glm::rotate(glm::rotate(glm::translate(glm::mat4(1.0F), origin),
                                glm::radians(yawDegrees), vec3{0.0F, 1.0F, 0.0F}),
                    glm::radians(tiltDegrees), vec3{1.0F, 0.0F, 0.0F});
    for (const PropPart& piece : model) {
        const glm::mat4 joint =
            glm::rotate(glm::translate(base, piece.pivot * scale),
                        glm::radians(piece.angleX), vec3{1.0F, 0.0F, 0.0F});
        part(piece,
             Transform{.position = vec3(joint * glm::vec4(piece.base * scale, 1.0F)),
                       .rotationDegrees = {tiltDegrees + piece.angleX, yawDegrees,
                                           0.0F},
                       .scale = piece.size * scale});
    }
}

void CityView::SubmitModel(RenderQueue& queue, const PropModel& model,
                           vec3 origin, float yawDegrees, float tiltDegrees,
                           vec3 tint, float scale) {
    ForEachPart(model, origin, yawDegrees, tiltDegrees, scale,
                [&](const PropPart& part, const Transform& transform) {
                    const auto material = PartMaterial(part, tint);
                    if (part.glass) {
                        queue.SubmitTransparentMesh(*assets_.cube, transform,
                                                    material, kGlassOpacity);
                    } else {
                        queue.SubmitOpaqueMesh(*assets_.cube, transform,
                                               material);
                    }
                });
}

void CityView::SubmitBox(RenderQueue& queue, vec3 minimum, vec3 maximum,
                         vec3 color, bool glass) {
    const Transform transform{
        .position = {(minimum.x + maximum.x) * 0.5F, minimum.y,
                     (minimum.z + maximum.z) * 0.5F},
        .rotationDegrees = vec3(0.0F),
        .scale = maximum - minimum};
    const auto material = assets_.palette->Get(color);
    if (glass) {
        queue.SubmitTransparentMesh(*assets_.cube, transform, material,
                                    kGlassOpacity);
    } else {
        queue.SubmitOpaqueMesh(*assets_.cube, transform, material);
    }
}

void CityView::SubmitUnitSigns(RenderQueue& queue) const {
    for (const UnitSign& sign : unitSigns_) {
        const auto room = rooms_.Find(sign.room);
        if (!room) {
            continue;
        }
        const bool venue = KindHasNeonSign(room->room->kind);
        if (!venue && room->room->kind != sim::RoomKind::VacantStore) {
            continue;
        }
        // Venues glow in their colour; an empty unit has a dull "to let"
        // board.
        const vec3 color = venue ? StoreNeon(room->room->kind) : kToLetBoard;
        const Transform transform{.position = sign.panel,
                                  .rotationDegrees = vec3(0.0F),
                                  .scale = {sign.width, 0.45F * kS, 0.15F * kS}};
        queue.SubmitOpaqueMesh(*assets_.cube, transform,
                               venue ? assets_.palette->GetGlowing(color, color * kGlow)
                                     : assets_.palette->Get(color));
    }
}

void CityView::SubmitInterior(RenderQueue& queue, const WorldFrame& frame,
                              double renderTick, const Selection& selection) {
    const BuildingShape& shape = shapes_.at(selection.building.value);
    const std::uint32_t current = std::min(selection.floor, shape.floors - 1);
    const float halfWidth = kFootprintWidthMeters * 0.5F;
    const float halfDepth = kFootprintDepthMeters * 0.5F;
    const float yawOffset = shape.turned ? 180.0F : 0.0F;

    // The cutaway (task R, step R4): the building's own walls up to the open
    // floor, nothing above it, and the open floor standing on a slab the
    // shape of its plate.
    const sim::Building* building = city_.FindBuilding(selection.building);
    const auto worldBox = [&](vec3 minimum, vec3 maximum) {
        const vec3 a = ToWorld(shape, current, minimum);
        const vec3 b = ToWorld(shape, current, maximum);
        return std::make_pair(glm::min(a, b), glm::max(a, b));
    };
    if (building != nullptr) {
        const std::shared_ptr<const Material> walls =
            building->kind == sim::BuildingKind::Habitat ? assets_.habitat : assets_.workplace;
        for (const MassBox& box : MassingOf(*building)) {
            if (box.firstFloor >= current) {
                continue;
            }
            const float first = static_cast<float>(box.firstFloor) * kFloorHeight;
            const float end = static_cast<float>(std::min(box.endFloor, current)) * kFloorHeight;
            const float x = (box.x0 + box.x1) * 0.5F;
            const float z = (box.z0 + box.z1) * 0.5F;
            const vec3 middle = shape.turned ? vec3{-x, 0.0F, -z} : vec3{x, 0.0F, z};
            queue.SubmitOpaqueMesh(
                *assets_.cube,
                Transform{.position = shape.center + (middle * kS) + vec3{0.0F, first, 0.0F},
                          .rotationDegrees = vec3(0.0F),
                          .scale = {(box.x1 - box.x0) * kS, end - first,
                                    (box.z1 - box.z0) * kS}},
                walls);
        }
        for (const PlateRect& rect : RectsOf(PlateOf(*building, current),
                                             CoreOf(building->style))) {
            const auto [minimum, maximum] =
                worldBox({rect.x0, -kSlabMeters, rect.z0}, {rect.x1, 0.0F, rect.z1});
            SubmitBox(queue, minimum, maximum, kConcrete, false);
        }
    } else {
        const auto [minimum, maximum] =
            worldBox({-halfWidth, -kSlabMeters, -halfDepth}, {halfWidth, 0.0F, halfDepth});
        SubmitBox(queue, minimum, maximum, kConcrete, false);
    }

    const FloorPlan& plan = PlanOf(selection.building, current);
    // The cutaway's kit (task S6, step S6b): the interior re-planned the way
    // the sim cut it - the plan the building's rooms stand in, the pieces
    // built from it - and cut the way the lab cuts the open floor. The
    // re-plan is cached while the building stays open and rebuilt when its
    // height or its recorded demands change; the batches, when the floor
    // changes. A building gone from the city keeps its fallback slab alone.
    if (building != nullptr) {
        if (!kitLoaded_) {
            LoadKitMeshes();
        }
        const std::span<const sim::Project> projects =
            frame.projects != nullptr ? std::span<const sim::Project>{*frame.projects}
                                      : std::span<const sim::Project>{};
        bool replanned = false;
        if (!interior_ || interior_->building != building->id.value ||
            interior_->floors != building->floors ||
            interior_->demandCount != building->floorDemand.size()) {
            interior_ = OpenInterior{.building = building->id.value,
                                     .floors = building->floors,
                                     .demandCount = building->floorDemand.size(),
                                     .replan = ReplanInterior(*building, projects),
                                     .floor = current};
            replanned = true;
        }
        if (replanned) {
            // The building's cached plans were built before this re-plan
            // (PlanOf): patch their spots onto its furniture and drop the
            // ways built from the old spots (task S6, step S6c).
            for (auto& [key, plan] : plans_) {
                if (key.first == building->id.value) {
                    PatchFloorSpots(plan, *building, interior_->replan,
                                    key.second);
                }
            }
            roomWays_.clear();
        }
        if (replanned || interior_->floor != current) {
            interior_->floor = current;
            interior_->batches.clear();
            // The pieces of every standing floor, each from the read its plan
            // was cut with, then the lab's cut of the open floor.
            std::vector<KitPiece> shown;
            for (std::size_t floor = 0; floor < interior_->replan.floorRead.size();
                 ++floor) {
                const InteriorRead& read =
                    interior_->replan.reads.at(interior_->replan.floorRead.at(floor));
                for (const KitPiece& piece : read.pieces) {
                    if (piece.floor == floor) {
                        shown.push_back(piece);
                    }
                }
            }
            const KitParams& params = interior_->replan.reads
                                          .at(interior_->replan.floorRead.at(current))
                                          .params;
            const std::vector<KitDraw> draws =
                LookOf(CutPieces(shown, current, params, kitMeshBounds_),
                       building->id.value, kitMeshBounds_);
            // Batches grouped by mesh and material, as BatchStaticsFor groups
            // the statics. A piece's y is absolute - its floor is baked in -
            // so a piece stands at its own height, not raised by the floor
            // the way ToWorld raises plan meters; a turned building's pieces
            // turn half round with it.
            struct Group {
                const Mesh* mesh;
                std::shared_ptr<const Material> material;
                std::vector<Transform> transforms;
            };
            std::map<std::pair<const Mesh*, const Material*>, Group> groups;
            const float turn = shape.turned ? 180.0F : 0.0F;
            for (const KitDraw& draw : draws) {
                const auto ornament = static_cast<std::size_t>(draw.ornament);
                const Mesh* mesh = draw.ornament == Ornament::None
                                       ? assets_.cube.get()
                                       : draw.accent ? kitAccents_.at(ornament).get()
                                                     : kitMeshes_.at(ornament).get();
                const vec3 at = draw.transform.position;
                const vec3 placed = shape.turned ? vec3{-at.x, at.y, -at.z} : at;
                const std::shared_ptr<const Material> material =
                    draw.glow == vec3(0.0F)
                        ? assets_.palette->Get(draw.color)
                        : assets_.palette->GetGlowing(draw.color, draw.glow);
                Group& group = groups[{mesh, material.get()}];
                group.mesh = mesh;
                group.material = material;
                group.transforms.push_back(
                    {.position = shape.center + (placed * kS),
                     .rotationDegrees =
                         draw.transform.rotationDegrees + vec3{0.0F, turn, 0.0F},
                     .scale = draw.transform.scale * kS});
            }
            interior_->batches.reserve(groups.size());
            for (auto& [key, group] : groups) {
                interior_->batches.push_back(
                    MeshBatch(*group.mesh, gsl_lite::not_null{group.material},
                              std::move(group.transforms)));
            }
        }
        for (const MeshBatch& batch : interior_->batches) {
            queue.SubmitOpaqueBatch(batch);
        }
    }
    // The elevator cars in their glass shafts, each where its sweep has it at
    // this minute (the simulation's own formula, so a robot riding one stands
    // in the car it is drawn in).
    // The car stands at its door's middle from the plan's shafts of the open
    // building's plan read (task S6, step S6d), a car clamping to them; the
    // old plate doors stand by where no read gives a door, until S6e deletes
    // them.
    std::vector<float> doorMiddles;
    if (building != nullptr && interior_ && interior_->building == building->id.value &&
        current < interior_->replan.floorRead.size()) {
        const InteriorRead& read =
            interior_->replan.reads.at(interior_->replan.floorRead.at(current));
        for (const NavPoint& door : LiftDoors(read.params, read.interior, current)) {
            doorMiddles.push_back(door.position.x);
        }
    }
    for (std::uint32_t car = 0; car < plan.elevatorCars; ++car) {
        const double floor =
            sim::CarFloorAt(shape.floors, car, renderTick, sim::ElevatorRules{});
        const float lift = static_cast<float>(floor - static_cast<double>(current)) *
                           kFloorHeightMeters;
        if (lift < -kFloorHeightMeters || lift > kFloorHeightMeters) {
            continue;
        }
        const float middle =
            doorMiddles.empty()
                ? ElevatorDoor(plan.elevatorCars, car, current,
                               building != nullptr ? CoreOf(building->style) : CorePlace::West)
                      .position.x
                : doorMiddles.at(
                      std::min(car, static_cast<std::uint32_t>(doorMiddles.size()) - 1U));
        const float half = plan.elevatorCars == 1 ? 0.9F : 0.7F;
        const auto [minimum, maximum] =
            worldBox({middle - half, lift, -4.9F}, {middle + half, lift + 2.4F, -2.3F});
        SubmitBox(queue, minimum, maximum, vec3{0.55F, 0.58F, 0.62F}, false);
    }
    // Robots inside, in id order per room.
    std::map<std::uint64_t, std::vector<sim::EntityId>> occupants;
    for (const RobotFrame& robot : frame.robots) {
        // Drivers out on the line are not in their crew room.
        if (robot.activity != sim::RobotActivity::Walking && !DriverAway(robot, renderTick)) {
            occupants[robot.location.value].push_back(robot.id);
        }
    }
    const double minute = std::fmod(renderTick, static_cast<double>(sim::kMinutesPerDay));
    const bool night = minute >= kBedtime || minute < kWakeUp;

    // Lamps are on where they would be: in corridors always, at home while
    // someone is up, in venues while open or busy, at work while working.
    for (const Lamp& lamp : plan.lamps) {
        if (litLamps_.size() >= kLampPool) {
            break;
        }
        bool on = true;
        vec3 color = kWarmLamp;
        if (const auto room = rooms_.Find(lamp.room)) {
            const bool occupied = occupants.contains(lamp.room.value);
            if (const sim::VenueRules* rules = sim::FindVenueRules(room->room->kind)) {
                on = occupied ||
                     sim::IsOpen(*rules, static_cast<std::uint32_t>(minute));
            } else if (room->room->kind == sim::RoomKind::Apartment) {
                on = occupied && !night;
            } else {
                on = occupied;
                color = kCoolLamp;
            }
        }
        if (on) {
            litLamps_.push_back(
                {.position = ToWorld(shape, current, lamp.position), .color = color});
        }
    }
    for (const RoomPlan& room : plan.rooms) {
        // The tile a room is picked by (task S6, step S6b): the rectangle of
        // the unit the room stands in on the re-planned floor - the homes and
        // the stores save their unit - and the old plan's own rectangle for
        // the rooms no unit was read for, whose `unit` is none.
        glm::vec3 minimum = room.minimum;
        glm::vec3 maximum = room.maximum;
        if (building != nullptr && interior_) {
            if (const auto found = rooms_.Find(room.room)) {
                if (HasPlanUnit(found->room->kind)) {
                    const LabRect unit =
                        UnitRectOf(interior_->replan, current, found->room->unit);
                    if (unit.x0 < unit.x1 && unit.z0 < unit.z1) {
                        minimum = {unit.x0, 0.0F, unit.z0};
                        maximum = {unit.x1, kWallHeightMeters, unit.z1};
                    }
                }
            }
        }
        const auto [tileMinimum, tileMaximum] = worldBox(minimum, maximum);
        roomTiles_.push_back({.room = room.room, .box = {tileMinimum, tileMaximum}});
        if (room.room == selection.room) {
            const Transform overlay{
                .position = {(tileMinimum.x + tileMaximum.x) * 0.5F,
                             tileMinimum.y + (0.03F * kS),
                             (tileMinimum.z + tileMaximum.z) * 0.5F},
                .rotationDegrees = vec3(0.0F),
                .scale = {tileMaximum.x - tileMinimum.x, 0.02F * kS,
                          tileMaximum.z - tileMinimum.z}};
            queue.SubmitTransparentMesh(*assets_.cube, overlay,
                                        assets_.palette->Get(kSelected),
                                        kHighlightOpacity);
        }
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

}  // namespace mechapunk
