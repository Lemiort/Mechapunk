// Drawing the open floor of a selected building: its re-planned kit pieces
// cut the way the lab cuts, the slab, the elevator cars, the lamps, the room
// tiles and the robots inside.

#include "CityView.hpp"
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <map>
#include <span>
#include <utility>
#include <vector>
#include <glm/common.hpp>
#include <glm/ext/matrix_transform.hpp>
#include <glm/geometric.hpp>
#include <glm/trigonometric.hpp>
#include "mechapunk/sim/Elevators.hpp"

#include "CityViewInternal.hpp"
#include "PlanWays.hpp"
#include "mechapunk/sim/architect/BuildingPlan.hpp"
#include "mechapunk/sim/architect/LabPlan.hpp"

namespace mechapunk {
namespace {

constexpr float kGlassOpacity = 0.3F;

constexpr float kHighlightOpacity = 0.3F;

constexpr vec3 kToLetBoard{0.55F, 0.55F, 0.5F};

// The lot's half-extents the plan's raw metres are shifted by, the way
// `GenerateBuilding` centres its interior (InteriorCut.cpp's LotShift,
// re-implemented here so the module stays self-contained).
glm::vec3 LotShift(const KitParams& params) {
    return {static_cast<float>(params.lotWidth) * 0.5F, 0.0F,
            static_cast<float>(params.lotDepth) * 0.5F};
}

// The rects of the lift shafts on `floor`, in the plan's raw lot metres,
// from the read's core the way `LiftDoors` places its doors (PlanWays.cpp):
// the shafts stand at the core's east end, and a stair's landing and run
// keep the first shaft's west wall off them. Nothing where the floor holds
// no plan or no shaft fits.
std::vector<LabRect> ComputeShaftRects(const InteriorRead& read, std::uint32_t floor) {
    std::vector<LabRect> shaftRects;
    const LabFloorPlan* found = nullptr;
    for (const LabFloorPlan& candidate : read.interior.floors) {
        if (candidate.floor == floor) {
            found = &candidate;
        }
    }
    if (found == nullptr) {
        return shaftRects;
    }
    const LabFloorPlan& planFloor = *found;
    const Stair stair = StairOf(read.params, read.interior);
    constexpr float kShaft = 2.2F;
    constexpr float kLanding = 1.2F;

    const float xs = planFloor.core.x0 + 0.2F;
    const float run = stair.x0 + stair.run - xs;
    for (std::uint32_t lift = 0; lift < read.interior.lifts; ++lift) {
        const float x1 = planFloor.core.x1 - 0.2F - (static_cast<float>(lift) * (kShaft + 0.2F));
        const float x0 = x1 - kShaft;
        if (x0 < xs + run + kLanding + 0.2F) {
            break;
        }
        const float z0 = planFloor.core.z0 + 0.1F;
        const float z1 = std::min(planFloor.core.z1 - 0.6F, z0 + kShaft);
        LabRect shaft;
        if (stair.flipped) {
            const float sum = planFloor.core.z0 + planFloor.core.z1;
            shaft = {x0, x1, sum - z1, sum - z0};
        } else {
            shaft = {x0, x1, z0, z1};
        }
        shaftRects.push_back(shaft);
    }

    return shaftRects;
}

}  // namespace

vec3 CityView::ToWorld(const BuildingShape& shape, std::uint32_t floor,
                       vec3 meters) const {
    return ShapeToWorld(shape, meters) +
           vec3{0.0F,
                (static_cast<float>(floor) * kFloorHeight) + (kSlabMeters * kS),
                0.0F};
}

const InteriorReplan& CityView::ReplanOf(const sim::Building& building) {
    if (interior_ && interior_->building == building.id.value) {
        return interior_->replan;
    }
    auto found = replans_.find(building.id.value);
    if (found == replans_.end() || found->second.floors != building.floors ||
        found->second.demandCount != building.floorDemand.size()) {
        const std::span<const sim::Project> projects =
            projects_ != nullptr ? std::span<const sim::Project>{*projects_}
                                 : std::span<const sim::Project>{};
        // The plans alone: a building not open draws no inside, and its rooms'
        // ways start at their doors.
        // REQ-099
        found = replans_
                    .insert_or_assign(building.id.value,
                                      ClosedReplan{.floors = building.floors,
                                                   .demandCount = building.floorDemand.size(),
                                                   .replan = ReplanInterior(building, projects, false)})
                    .first;
        // The rooms and ways read off the old plans go with them.
        std::erase_if(floorRooms_, [&](const auto& entry) { return entry.first.first == building.id.value; });
        for (const sim::Room& room : building.rooms) {
            roomWays_.erase(room.id.value);
        }
    }
    return found->second.replan;
}

void CityView::OpenInteriorOf(const sim::Building& building) {
    if (interior_ && interior_->building == building.id.value &&
        interior_->floors == building.floors &&
        interior_->demandCount == building.floorDemand.size()) {
        return;
    }
    const std::span<const sim::Project> projects =
        projects_ != nullptr ? std::span<const sim::Project>{*projects_}
                             : std::span<const sim::Project>{};
    // The batches are rebuilt for whichever floor is open next.
    interior_ = OpenInterior{.building = building.id.value,
                             .floors = building.floors,
                             .demandCount = building.floorDemand.size(),
                             .replan = ReplanInterior(building, projects),
                             .floor = std::numeric_limits<std::uint32_t>::max()};
    // The building's massing from the kit, with interiors off.
    interior_->massing = GenerateBuilding(PlanParamsOf(building));
    // The rooms and ways read off the plans before this re-plan - the plans
    // alone, without the furniture the spots stand on - go.
    std::erase_if(floorRooms_, [&](const auto& entry) { return entry.first.first == building.id.value; });
    for (const sim::Room& room : building.rooms) {
        roomWays_.erase(room.id.value);
    }
}

const std::vector<RoomPlan>& CityView::RoomsOn(sim::EntityId building, std::uint32_t floor) {
    const auto key = std::make_pair(building.value, floor);
    auto found = floorRooms_.find(key);
    if (found == floorRooms_.end()) {
        const sim::Building* source = city_.FindBuilding(building);
        found = floorRooms_
                    .emplace(key, source != nullptr
                                      ? RoomsOfFloor(*source, ReplanOf(*source), floor)
                                      : std::vector<RoomPlan>{})
                    .first;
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
    if (!partMeshes_.loaded) {
        partMeshes_.Load(assets_.ground, "robot", PartMeshName, prepared_);
    }
    ForEachPart(model, origin, yawDegrees, tiltDegrees, scale,
                [&](const PropPart& part, const Transform& transform) {
                    const auto material = PartMaterial(part, tint);
                    // A part with a model: the model, modelled with the box's
                    // base centred on its origin, stretched onto the box.
                    const auto index = static_cast<std::size_t>(part.mesh);
                    if (const Mesh* mesh = partMeshes_.meshes.at(index).get(); mesh != nullptr) {
                        Transform fitted = transform;
                        fitted.scale = transform.scale / partMeshes_.sizes.at(index);
                        queue.SubmitOpaqueMesh(*mesh, fitted, material);
                        return;
                    }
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
    const auto material = assets_.palette->Get(color, Finish::Matte, Pattern::None, Shelter::Indoors);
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

    // The cutaway (task R, step R4): the building's own walls up to the open
    // floor, nothing above it, and the open floor standing on a slab the
    // shape of its plate.
    // REQ-099
    const sim::Building* building = city_.FindBuilding(selection.building);
    const auto worldBox = [&](vec3 minimum, vec3 maximum) {
        const vec3 a = ToWorld(shape, current, minimum);
        const vec3 b = ToWorld(shape, current, maximum);
        return std::make_pair(glm::min(a, b), glm::max(a, b));
    };
    if (building != nullptr) {
        // Kit massing: below the open floor whole, the open floor cut, nothing above.
        // REQ-138
        const std::span<const KitPiece> massing = interior_ && interior_->building == building->id.value
                                                      ? std::span<const KitPiece>{interior_->massing}
                                                      : std::span<const KitPiece>{};
        if (!massing.empty()) {
            const KitParams& params = interior_->replan.reads.at(interior_->replan.floorRead.at(current)).params;
            std::vector<KitPiece> shown;
            for (const KitPiece& piece : massing) {
                if (piece.floor <= current) shown.push_back(piece);
            }
            const std::vector<KitDraw> draws = LookOf(CutPieces(shown, current, params, kitMeshBounds_),
                                                      building->id.value, kitMeshBounds_);
            // The facing's quarter turn about +y turns the whole building;
            // each piece's own turn goes with it (ShapeYawDegrees, task X
            // decision 6).
            // REQ-168
            const float turn = ShapeYawDegrees(shape);
            for (const KitDraw& draw : draws) {
                const auto ornament = static_cast<std::size_t>(draw.ornament);
                const Mesh* mesh = draw.ornament == Ornament::None ? assets_.cube.get()
                                                                    : draw.accent ? kitAccents_.at(ornament).get()
                                                                    : draw.soft   ? kitSofts_.at(ornament).get()
                                                                                  : kitMeshes_.at(ornament).get();
                const std::shared_ptr<const Material> material = draw.glow == vec3(0.0F)
                                                                      ? assets_.palette->Get(draw.color, draw.finish, draw.pattern, Shelter::Indoors)
                                                                      : assets_.palette->GetGlowing(draw.color, draw.glow, draw.finish, Shelter::Indoors);
                queue.SubmitOpaqueMesh(*mesh, Transform{.position = ShapeToWorld(shape, draw.transform.position),
                                                        .rotationDegrees = draw.transform.rotationDegrees + vec3{0.0F, turn, 0.0F},
                                                        .scale = draw.transform.scale * kS}, material);
            }
        }
    } else {
        const auto [minimum, maximum] = worldBox({-halfWidth, -kSlabMeters, -halfDepth}, {halfWidth, 0.0F, halfDepth});
        SubmitBox(queue, minimum, maximum, kConcrete, false);
    }

    // The cutaway's kit (task S6, step S6b): the interior re-planned the way
    // the sim cut it - the plan the building's rooms stand in, the pieces
    // built from it - and cut the way the lab cuts the open floor. The
    // re-plan is cached while the building stays open and rebuilt when its
    // height or its recorded demands change (`OpenInteriorOf`); the batches,
    // when the floor changes. A building gone from the city keeps its
    // fallback slab alone.
    // REQ-134
    if (building != nullptr) {
        if (!kitLoaded_) {
            LoadKitMeshes();
        }
        OpenInteriorOf(*building);
        if (interior_->floor != current) {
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
            // the way ToWorld raises plan meters; the facing's quarter turn
            // about +y turns the pieces with the building, and each piece's
            // own turn goes with it (ShapeYawDegrees, task X decision 6).
            struct Group {
                const Mesh* mesh;
                std::shared_ptr<const Material> material;
                std::vector<Transform> transforms;
            };
            std::map<std::pair<const Mesh*, const Material*>, Group> groups;
            const float turn = ShapeYawDegrees(shape);
            for (const KitDraw& draw : draws) {
                const auto ornament = static_cast<std::size_t>(draw.ornament);
                const Mesh* mesh = draw.ornament == Ornament::None
                                       ? assets_.cube.get()
                                       : draw.accent ? kitAccents_.at(ornament).get()
                                       : draw.soft   ? kitSofts_.at(ornament).get()
                                                     : kitMeshes_.at(ornament).get();
                // A sign's poster when its texture loaded (task AG).
                std::shared_ptr<const Material> material =
                    draw.ad >= 0 ? assets_.palette->GetPoster(draw.ad) : nullptr;
                if (material == nullptr) {
                    material = draw.glow == vec3(0.0F)
                                   ? assets_.palette->Get(draw.color, draw.finish, draw.pattern, Shelter::Indoors)
                                   : assets_.palette->GetGlowing(draw.color, draw.glow, draw.finish, Shelter::Indoors);
                }
                Group& group = groups[{mesh, material.get()}];
                group.mesh = mesh;
                group.material = material;
                group.transforms.push_back(
                    {.position = ShapeToWorld(shape, draw.transform.position),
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
    const std::vector<RoomPlan>& rooms = RoomsOn(selection.building, current);
    // Lift cars in shaft-based boxes from the re-planned floor's core.
    // REQ-138
    std::vector<float> doorMiddles;
    std::vector<LabRect> shaftRects;
    glm::vec3 shift{0.0F, 0.0F, 0.0F};
    if (building != nullptr && interior_ && interior_->building == building->id.value &&
        current < interior_->replan.floorRead.size()) {
        const InteriorRead& read = interior_->replan.reads.at(interior_->replan.floorRead.at(current));
        shift = LotShift(read.params);
        shaftRects = ComputeShaftRects(read, current);
        for (const NavPoint& door : LiftDoors(read.params, read.interior, current)) {
            // The doors stand in the plan's raw lot metres; the lot's
            // half-extents come off them the way `UnitRectOf` takes its rects
            // off, so the car's x matches the space `worldBox` reads.
            doorMiddles.push_back(door.position.x - shift.x);
        }
    }
    // As many cars as the simulation runs (`CarsOf`), each at its door - a
    // car past the plan's shafts at the last one - or at the core's hall
    // where the floor's core holds no shaft; none where the floor has no core.
    const std::uint32_t cars =
        building != nullptr ? sim::CarsOf(building->floors, sim::ElevatorRules{}) : 0U;
    if (doorMiddles.empty() && building != nullptr && interior_ &&
        current < interior_->replan.floorRead.size()) {
        const InteriorRead& read = interior_->replan.reads.at(interior_->replan.floorRead.at(current));
        if (const auto hall = CorePoint(read.params, read.interior, current)) {
            doorMiddles.push_back(hall->position.x - shift.x);
        }
    }
    for (std::uint32_t car = 0; car < cars && !doorMiddles.empty(); ++car) {
        const double floor = sim::CarFloorAt(shape.floors, car, renderTick, sim::ElevatorRules{});
        const float lift = static_cast<float>(floor - static_cast<double>(current)) * kFloorHeightMeters;
        if (lift < -kFloorHeightMeters || lift > kFloorHeightMeters) continue;
        // The car's x at its door, lot-centred, half the car's width each side.
        const float middle = doorMiddles.at(std::min(car, static_cast<std::uint32_t>(doorMiddles.size()) - 1U));
        const float half = cars == 1 ? 0.9F : 0.7F;
        if (!shaftRects.empty()) {
            // The car stands at its door's x, inside the shaft's z, the
            // shifted shaft rect placing it on the open floor.
            const LabRect& shaft = shaftRects.at(std::min(car, static_cast<std::uint32_t>(shaftRects.size()) - 1U));
            const auto [minimum, maximum] = worldBox({middle - half, lift, shaft.z0 - shift.z},
                                                     {middle + half, lift + 2.4F, shaft.z1 - shift.z});
            SubmitBox(queue, minimum, maximum, vec3{0.55F, 0.58F, 0.62F}, false);
        }
    }
    // Lamps over the floor's units and corridor (CityInteriorsLights.cpp).
    SubmitInteriorLamps(frame, renderTick, shape, current, building);
    for (const RoomPlan& room : rooms) {
        // The tile a room is picked by (task S6, steps S6b and S6f): the
        // rectangle of the unit the room stands in on the re-planned floor,
        // or its floor's core where no unit is left for it (`RoomsOfFloor`).
        // REQ-135
        const auto [tileMinimum, tileMaximum] = worldBox(room.minimum, room.maximum);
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
    }
    // Robots inside, in id order per room (CityRobots.cpp).
    SubmitFloorRobots(queue, frame, renderTick, selection, shape, current, rooms);
}

}  // namespace mechapunk
