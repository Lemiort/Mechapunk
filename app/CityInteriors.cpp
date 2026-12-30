// Drawing the open floor of a selected building: its re-planned kit pieces
// cut the way the lab cuts, the slab, the elevator cars, the lamps, the room
// tiles and the robots inside.

#include "CityView.hpp"
#include "StreetDoor.hpp"
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <iterator>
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

#include "CartonShelves.hpp"
#include "CityViewInternal.hpp"
#include "PlanWays.hpp"
#include "mechapunk/sim/architect/BuildingPlan.hpp"
#include "mechapunk/sim/architect/LabPlan.hpp"
#include "ObjectDraws.hpp"

namespace mechapunk {
namespace {


constexpr float kHighlightOpacity = 0.3F;

constexpr vec3 kToLetBoard{0.55F, 0.55F, 0.5F};

// The open floor's windows, seen through.
constexpr vec3 kClearPane{0.6F, 0.8F, 0.92F};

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
        std::erase_if(liftWays_, [&](const auto& entry) { return entry.first.first == building.id.value; });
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
    if (HasKit(building.style)) {
        interior_->massing = GenerateBuilding(DrawnParamsOf(building));
    }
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
    ForEachPropPart(model, origin, yawDegrees, tiltDegrees, scale, part);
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
    const auto material = assets_.palette->Get(color, Finish::Matte, Pattern::None, Shelter::Indoors);
    if (glass) {
        queue.SubmitTransparentMesh(*assets_.cube, transform, material,
                                    kGlassOpacity);
    } else {
        queue.SubmitOpaqueMesh(*assets_.cube, transform, material);
    }
}

void CityView::SubmitUnitSigns(RenderQueue& queue, sim::EntityId open) const {
    for (const UnitSign& sign : unitSigns_) {
        const auto room = rooms_.Find(sign.room);
        if (!room || (sign.onCanopy && room->building->id == open)) {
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
                                  .rotationDegrees = {0.0F, sign.yawDegrees, 0.0F},
                                  .scale = {sign.width, kShopSignHeight * kS, kShopSignDepth * kS}};
        queue.SubmitOpaqueMesh(*assets_.cube, transform,
                               venue ? assets_.palette->GetGlowing(color, color * kGlow)
                                     : assets_.palette->Get(color));
    }
}

// Batches grouped by mesh and material, as BatchStaticsFor groups the statics. A
// piece's y is absolute - its floor is baked in - so a piece stands at its own
// height, not raised by the floor the way ToWorld raises plan meters; the facing's
// quarter turn about +y turns the pieces with the building, and each piece's own
// turn goes with it (ShapeYawDegrees, task X decision 6). With `rooms` a window
// shows the room its floor of that building has.
// REQ-168
std::vector<MeshBatch> CityView::InteriorBatches(std::span<const KitDraw> draws, const BuildingShape& shape,
                                                 const sim::Building* rooms) const {
    struct Group {
        const Mesh* mesh{};
        std::shared_ptr<const Material> material;
        std::vector<Transform> transforms;
    };
    std::map<std::pair<const Mesh*, const Material*>, Group> groups;
    const float turn = ShapeYawDegrees(shape);
    for (const KitDraw& draw : draws) {
        const auto ornament = static_cast<std::size_t>(draw.ornament);
        const Mesh* mesh = draw.ornament == Ornament::None ? assets_.cube.get()
                           : draw.accent                   ? kitAccents_.at(ornament).get()
                           : draw.soft                     ? kitSofts_.at(ornament).get()
                                                           : kitMeshes_.at(ornament).get();
        if (mesh == nullptr) {
            continue;  // A carton's or a label's model that did not load.
        }
        // A sign's poster when its texture loaded (task AG).
        std::shared_ptr<const Material> material = draw.ad >= 0 ? assets_.palette->GetPoster(draw.ad) : nullptr;
        if (material == nullptr) {
            material = rooms != nullptr && draw.pane && assets_.windows != nullptr
                           ? assets_.windows->Of(draw, WindowRoomOf(*rooms, draw.floor))
                       : draw.glow == vec3(0.0F)
                           ? assets_.palette->Get(draw.color, draw.finish, draw.pattern, Shelter::Indoors)
                           : assets_.palette->GetGlowing(draw.color, draw.glow, draw.finish, Shelter::Indoors);
        }
        Group& group = groups[{mesh, material.get()}];
        group.mesh = mesh;
        group.material = material;
        group.transforms.push_back({.position = ShapeToWorld(shape, draw.transform.position),
                                    .rotationDegrees = draw.transform.rotationDegrees + vec3{0.0F, turn, 0.0F},
                                    .scale = draw.transform.scale * kS});
    }
    std::vector<MeshBatch> batches;
    batches.reserve(groups.size());
    for (auto& [key, group] : groups) {
        batches.emplace_back(*group.mesh, gsl_lite::not_null{group.material}, std::move(group.transforms));
    }
    return batches;
}

// REQ-329
void CityView::SubmitCartons(RenderQueue& queue, const WorldFrame& frame, const BuildingShape& shape, std::uint32_t floor) {
    if (frame.warehouses == nullptr) {
        return;
    }
    const auto stock = frame.warehouses->find(interior_->building);
    if (stock == frame.warehouses->end()) {
        interior_->cartons.clear();
        interior_->cartonsFloor.reset();
        return;
    }
    if (interior_->cartonsFloor != floor || interior_->stock != stock->second) {
        interior_->cartonsFloor = floor;
        interior_->stock = stock->second;
        // All the building's racks share its stock; those above the open floor
        // are not seen.
        std::vector<KitPiece> racks;
        for (std::size_t at = 0; at < interior_->replan.floorRead.size(); ++at) {
            std::ranges::copy_if(interior_->replan.reads.at(interior_->replan.floorRead.at(at)).pieces, std::back_inserter(racks),
                                 [&](const KitPiece& piece) { return piece.floor == at && piece.ornament == Ornament::Rack; });
        }
        std::vector<KitDraw> draws = CartonDraws(CartonsOn(racks, interior_->stock));
        std::erase_if(draws, [&](const KitDraw& draw) { return draw.floor > floor; });
        interior_->cartons = InteriorBatches(draws, shape);
    }
    for (const MeshBatch& batch : interior_->cartons) {
        queue.SubmitOpaqueBatch(batch);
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
    if (building == nullptr) {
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
        // A building without a kit has no plan to open (REQ-304).
        if (interior_->floor != current && current < interior_->replan.floorRead.size()) {
            interior_->floor = current;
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
            interior_->batches = InteriorBatches(
                LookOf(CutPieces(shown, current, params, kitMeshBounds_), building->id.value, kitMeshBounds_), shape);
            // Kit massing: below the open floor whole, with rooms painted behind
            // its windows; the open floor cut; nothing above.
            // REQ-138 REQ-304
            std::vector<KitDraw> walls = LookOf(CutPieces(interior_->massing, current, params, kitMeshBounds_),
                                                building->id.value, kitMeshBounds_);
            const auto open = std::ranges::stable_partition(
                walls, [&](const KitDraw& draw) { return !draw.pane || draw.floor != current; });
            interior_->panes.assign(open.begin(), open.end());
            walls.erase(open.begin(), open.end());
            interior_->walls = InteriorBatches(walls, shape, building);
        }
        for (const MeshBatch& batch : interior_->walls) {
            queue.SubmitOpaqueBatch(batch);
        }
        // The open floor's glass is glass: its rooms show through.
        for (const KitDraw& pane : interior_->panes) {
            queue.SubmitTransparentMesh(
                *assets_.cube,
                {.position = ShapeToWorld(shape, pane.transform.position),
                 .rotationDegrees = pane.transform.rotationDegrees + vec3{0.0F, ShapeYawDegrees(shape), 0.0F},
                 .scale = pane.transform.scale * kS},
                assets_.palette->Get(kClearPane, pane.finish, Pattern::None, Shelter::Indoors), kGlassOpacity);
        }
        for (const MeshBatch& batch : interior_->batches) {
            queue.SubmitOpaqueBatch(batch);
        }
        SubmitCartons(queue, frame, shape, current);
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
