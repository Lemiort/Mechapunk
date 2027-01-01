// The parts of the city that never move, built once into static batches:
// buildings, facades, parks, street lamps.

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
#include "ObjectDraws.hpp"
#include "StreetLamp.hpp"

namespace mechapunk {
namespace {



// Street lamps: one every 60 m along each street, alternating sides, a
// 6 m pole and a downward cone.
constexpr float kStreetLampSpacing = 60.0F * kS;

constexpr vec3 kStreetLampBulb = kStreetLampBulbMeters * kS;

}  // namespace

void CityView::BuildStaticBatches() {
    // Statics away from buildings are grouped in square cells this wide, so
    // the renderer can skip the cells out of view. Large ones: a cell takes a
    // draw a material in every shadow layer, and from above all are in view
    // (REQ-286).
    constexpr float kCell = 400.0F * kS;
    using Key = std::tuple<std::uint64_t, std::int64_t, std::int64_t, const Mesh*,
                           const Material*>;
    struct Group {
        const Mesh* mesh;
        std::shared_ptr<const Material> material;
        std::vector<Transform> transforms;
    };
    std::map<Key, Group> groups;
    const auto add = [&](std::uint64_t building, const StaticItem& item) {
        std::int64_t cellX = 0;
        std::int64_t cellZ = 0;
        if (building == 0) {
            cellX = static_cast<std::int64_t>(std::floor(item.transform.position.x / kCell));
            cellZ = static_cast<std::int64_t>(std::floor(item.transform.position.z / kCell));
        }
        Group& group = groups[{building, cellX, cellZ, item.mesh, item.material.get()}];
        group.mesh = item.mesh;
        group.material = item.material;
        group.transforms.push_back(item.transform);
    };
    // Cubes on a building's footprint (windows, signs) belong to it, and
    // hide with its block while it is open; streets never do. Each
    // building's footprint is its own lot (task S4a).
    const auto owner = [&](const StaticItem& item) -> std::uint64_t {
        if (item.mesh != assets_.cube.get() || item.material == assets_.road) {
            return 0;
        }
        for (const auto& [id, shape] : shapes_) {
            const vec3 offset = glm::abs(item.transform.position - shape.center);
            // The lot's width runs along its street, so the world's x and z
            // extents swap when the front faces +x or -x (ShapeHalfExtentsXZ).
            const vec2 half = ShapeHalfExtentsXZ(shape);
            if (offset.x <= half.x + (0.1F * kS) &&
                offset.z <= half.y + (0.1F * kS)) {
                return id;
            }
        }
        return 0;
    };
    for (const StaticItem& item : statics_) {
        add(owner(item), item);
    }
    staticBatches_.reserve(groups.size());
    for (auto& [key, group] : groups) {
        staticBatches_.push_back(
            {.building = std::get<0>(key),
             .batch = MeshBatch(*group.mesh, gsl_lite::not_null{group.material},
                                group.transforms)});
    }
    statics_.clear();
    statics_.shrink_to_fit();
}

// Appends the items just pushed into statics_ as batches owned by `building`,
// so they hide with its block while it is open. Unlike BuildStaticBatches this
// runs after the constructor, one building at a time (task D, step D4).
void CityView::BatchStaticsFor(std::uint64_t building) {
    for (MeshBatch& batch : BatchCopies(statics_)) {
        staticBatches_.push_back({.building = building, .batch = std::move(batch)});
    }
    statics_.clear();
    statics_.shrink_to_fit();
}

// REQ-168 REQ-259
void CityView::AddPark(sim::LandRect lot, sim::Pcg32& random) {
    const vec3 center{(static_cast<float>(lot.x0 + lot.x1)) * 0.5F * kS, 0.0F,
                      (static_cast<float>(lot.z0 + lot.z1)) * 0.5F * kS};
    const ParkShape park = ShapeOfPark(lot, random);
    for (const ParkSlab& slab : park.slabs) {
        statics_.push_back({.mesh = assets_.cube.get(),
                            .transform = {.position = center,
                                          .rotationDegrees = vec3(0.0F),
                                          .scale = slab.size * kS},
                            .material = assets_.palette->Get(slab.color, Finish::Matte, slab.pattern)});
    }
    for (const ParkProp& prop : park.props) {
        AddStaticModel(Prop(prop.kind), center + (prop.offset * kS), prop.yawDegrees);
    }
}

// REQ-303
void CityView::AddSquare() {
    if (!city_.centre) {
        return;
    }
    const vec3 middle = SquareMiddle();
    const SquareShape& square = ShapeOfSquare();
    for (const SquareSlab& slab : square.slabs) {
        statics_.push_back({.mesh = assets_.cube.get(),
                            .transform = {.position = middle + (slab.middle * kS),
                                          .rotationDegrees = vec3(0.0F),
                                          .scale = slab.size * kS},
                            .material = assets_.palette->Get(slab.color, Finish::Matte, slab.pattern)});
    }
    for (const ParkProp& prop : square.props) {
        const vec3 at = middle + (prop.offset * kS);
        AddStaticModel(Prop(prop.kind), at, prop.yawDegrees);
        if (prop.kind == PropKind::StreetLamp) {
            const float yaw = glm::radians(prop.yawDegrees);
            streetLamps_.push_back({.bulb = at + (vec3{std::sin(yaw), 0.0F, std::cos(yaw)} * kStreetLampBulb.z) +
                                            vec3{0.0F, kStreetLampBulb.y, 0.0F},
                                    .above = kStreetLampBulb.y});
        }
    }
    centreMeshes_.Load(assets_.ground, "centre", CentrePieceName, prepared_);
    const std::vector<ObjectDraw> monument = MonumentDraws();
    for (std::size_t piece = 0; piece < monument.size(); ++piece) {
        const Mesh* mesh = centreMeshes_.Of(static_cast<CentrePiece>(piece));
        if (mesh == nullptr) {
            continue;
        }
        const ObjectDraw& draw = monument[piece];
        statics_.push_back({.mesh = mesh,
                            .transform = {.position = middle, .rotationDegrees = vec3(0.0F), .scale = vec3(kS)},
                            .material = assets_.palette->Get(draw.color, draw.finish, draw.pattern)});
    }
    // Floodlights on the monument.
    // REQ-313
    for (const ObjectDraw& draw : FloodDraws()) {
        statics_.push_back({.mesh = assets_.cube.get(),
                            .transform = {.position = middle + (draw.transform.position * kS),
                                          .rotationDegrees = draw.transform.rotationDegrees,
                                          .scale = draw.transform.scale * kS},
                            .material = draw.glow == vec3(0.0F)
                                            ? assets_.palette->Get(draw.color, draw.finish)
                                            : assets_.palette->GetGlowing(draw.color, draw.glow, draw.finish)});
    }
    for (const FloodLamp& flood : kMonumentFloods) {
        streetLamps_.push_back({.bulb = middle + (flood.lens * kS),
                                .above = glm::distance(flood.lens, kMonumentAim) * kS,
                                .aim = middle + (kMonumentAim * kS),
                                .color = flood.color,
                                .cutoff = kFloodCutoff});
    }
}

// REQ-306
void CityView::AddClock() {
    const auto hall = city_.centre ? shapes_.find(city_.centre->cityHall.value) : shapes_.end();
    if (hall == shapes_.end()) {
        return;
    }
    const float yaw = ShapeYawDegrees(hall->second);
    const auto add = [&](CentrePiece piece, const ObjectDraw& draw) {
        const Mesh* mesh = centreMeshes_.Of(piece);
        if (mesh == nullptr) {
            return;
        }
        statics_.push_back({.mesh = mesh,
                            .transform = {.position = ShapeToWorld(hall->second, draw.transform.position),
                                          .rotationDegrees = draw.transform.rotationDegrees + vec3{0.0F, yaw, 0.0F},
                                          .scale = vec3(kS)},
                            .material = draw.glow == vec3(0.0F)
                                            ? assets_.palette->Get(draw.color, draw.finish)
                                            : assets_.palette->GetGlowing(draw.color, draw.glow, draw.finish)});
    };
    const std::vector<ObjectDraw> faces = ClockFaceDraws();
    for (std::size_t index = 0; index < faces.size(); ++index) {
        // Every face is followed by its rim.
        add(index % 2 == 0 ? CentrePiece::ClockFace : CentrePiece::ClockRim, faces[index]);
    }
    add(CentrePiece::Emblem, EmblemDraw());
    BatchStaticsFor(hall->first);
}

void CityView::SubmitClock(RenderQueue& queue, double renderTick, sim::EntityId open) const {
    const auto hall = city_.centre ? shapes_.find(city_.centre->cityHall.value) : shapes_.end();
    if (hall == shapes_.end() || open.value == hall->first) {
        return;
    }
    for (const ObjectDraw& draw : ClockHandDraws(std::fmod(renderTick, static_cast<double>(sim::kMinutesPerDay)))) {
        queue.SubmitOpaqueMesh(*assets_.cube,
                               {.position = hall->second.center + (draw.transform.position * kS),
                                .rotationDegrees = draw.transform.rotationDegrees,
                                .scale = draw.transform.scale * kS},
                               assets_.palette->Get(draw.color, draw.finish));
    }
}

void CityView::AddStreetLamps(std::size_t firstEdge) {
    const PropModel& lamp = Prop(PropKind::StreetLamp);
    for (const sim::CityEdge& edge : std::span{city_.edges}.subspan(firstEdge)) {
        const vec3 from = NodePosition(edge.from);
        const vec3 to = NodePosition(edge.to);
        const float length = glm::length(to - from);
        if (length <= 0.0F) {
            continue;
        }
        const vec3 along = (to - from) / length;
        const vec3 across{-along.z, 0.0F, along.x};
        const int count =
            std::max(1, static_cast<int>(length / kStreetLampSpacing));
        for (int index = 0; index < count; ++index) {
            // Between intersections, on alternating pavements, the head
            // reaching out over the road. The base stands in the middle of
            // the pavement: half the carriageway plus half the pavement
            // (task X, decision 1).
            const float side = index % 2 == 0 ? 1.0F : -1.0F;
            const vec3 facing = -across * side;
            const vec3 base =
                from + (along * (length * (static_cast<float>(index) + 0.5F) /
                                 static_cast<float>(count))) +
                (across * side *
                 (kStreetWidth * 0.5F - (sim::kPavementMeters * 0.5F * kS))) +
                vec3{0.0F, kStreetHeight, 0.0F};
            const float yaw = glm::degrees(std::atan2(facing.x, facing.z));
            AddStaticModel(lamp, base, yaw);
            streetLamps_.push_back({.bulb = base + (facing * kStreetLampBulb.z) + vec3{0.0F, kStreetLampBulb.y, 0.0F},
                                    .above = kStreetLampBulb.y});
        }
    }
}

void CityView::AddStaticBeam(vec3 from, vec3 to, float width, float height, vec3 color) {
    // Turned to the span's heading, and tilted to its slope, so a beam up a
    // ramp climbs with it instead of standing level (the cube's local x
    // rotation comes first: a negative pitch lifts its +z end).
    const vec3 span = to - from;
    const float length = glm::length(span);
    const float pitch = length > 0.0F ? -glm::degrees(std::asin(span.y / length)) : 0.0F;
    statics_.push_back(
        {.mesh = assets_.cube.get(),
         .transform = {.position = (from + to) * 0.5F,
                       .rotationDegrees = {pitch, glm::degrees(std::atan2(span.x, span.z)), 0.0F},
                       .scale = {width, height, length}},
         .material = assets_.palette->Get(color)});
}

void CityView::AddStaticBox(vec3 minimum, vec3 maximum, vec3 color, bool glows) {
    statics_.push_back(
        {.mesh = assets_.cube.get(),
         .transform = {.position = {(minimum.x + maximum.x) * 0.5F, minimum.y,
                                    (minimum.z + maximum.z) * 0.5F},
                       .rotationDegrees = vec3(0.0F),
                       .scale = maximum - minimum},
         .material = glows ? assets_.palette->GetGlowing(color, color * kGlow)
                           : assets_.palette->Get(color)});
}

void CityView::AddInfra(const InfraItem& item) {
    if (!infraMeshes_.loaded) {
        infraMeshes_.Load(assets_.ground, "metro", InfraPieceName, prepared_);
    }
    if (const Mesh* mesh = infraMeshes_.Of(item.piece); mesh != nullptr) {
        StaticItem made{.mesh = mesh,
                        .transform = item.transform,
                        .material = item.glows ? assets_.palette->GetGlowing(item.color, item.color * kGlow, item.finish)
                                               : assets_.palette->Get(item.color, item.finish, item.pattern)};
        // REQ-290
        if (item.piece == InfraPiece::Viaduct) {
            const StaticItem beam{.mesh = assets_.cube.get(), .transform = BeamOf(item), .material = made.material};
            tracks_.Add(std::move(made), beam, kS);
        } else if (item.piece == InfraPiece::Rail) {
            tracks_.Add(std::move(made), std::nullopt, kS);
        } else {
            statics_.push_back(std::move(made));
        }
    }
}

std::shared_ptr<const Material> CityView::PartMaterial(const PropPart& part,
                                                       vec3 tint) const {
    const PartLook look = LookOfPart(part, tint);
    return look.glows ? assets_.palette->GetGlowing(look.color, look.glow, look.finish)
                      : assets_.palette->Get(look.color, look.finish, look.pattern);
}

void CityView::AddStaticModel(const PropModel& model, vec3 origin,
                              float yawDegrees) {
    ForEachPart(model, origin, yawDegrees, 0.0F, kS,
                [&](const PropPart& part, const Transform& transform) {
                    statics_.push_back(
                        {.mesh = assets_.cube.get(),
                         .transform = transform,
                         .material = PartMaterial(part, part.color)});
                });
}

}  // namespace mechapunk
