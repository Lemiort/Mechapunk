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

namespace mechapunk {
namespace {

constexpr vec3 kGrass{0.16F, 0.32F, 0.17F};

constexpr vec3 kPavement{0.36F, 0.36F, 0.38F};

// Street lamps: one every 60 m along each street, alternating sides, a
// 6 m pole and a downward cone.
constexpr float kStreetLampSpacing = 60.0F * kS;

constexpr vec3 kStreetLampBulb{0.0F, 5.82F * kS, 1.45F * kS};

}  // namespace

void CityView::BuildStaticBatches() {
    // Statics away from buildings are grouped in square cells this wide, so
    // the renderer can skip the cells out of view.
    constexpr float kCell = 100.0F * kS;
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
    for (const auto& [id, blocks] : buildingBlocks_) {
        for (const StaticItem& block : blocks) {
            add(id, block);
        }
    }
    buildingBlocks_.clear();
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
    struct Group {
        const Mesh* mesh;
        std::shared_ptr<const Material> material;
        std::vector<Transform> transforms;
    };
    std::map<std::pair<const Mesh*, const Material*>, Group> groups;
    for (const StaticItem& item : statics_) {
        Group& group = groups[{item.mesh, item.material.get()}];
        group.mesh = item.mesh;
        group.material = item.material;
        group.transforms.push_back(item.transform);
    }
    for (auto& [key, group] : groups) {
        staticBatches_.push_back(
            {.building = building,
             .batch = MeshBatch(*group.mesh, gsl_lite::not_null{group.material},
                                group.transforms)});
    }
    statics_.clear();
    statics_.shrink_to_fit();
}

void CityView::AddPark(sim::LandRect lot, sim::Pcg32& random) {
    // The park fills its lot (task X, step X6b2): grass over the whole rect,
    // a path along its longer axis - the stretch's direction - trees either
    // side of the path, and benches along it.
    // REQ-168
    const float widthMeters = static_cast<float>(lot.x1 - lot.x0);
    const float depthMeters = static_cast<float>(lot.z1 - lot.z0);
    const bool alongX = widthMeters >= depthMeters;
    const float along = std::max(widthMeters, depthMeters);
    const float across = std::min(widthMeters, depthMeters);
    const vec3 center{(static_cast<float>(lot.x0 + lot.x1)) * 0.5F * kS, 0.0F,
                      (static_cast<float>(lot.z0 + lot.z1)) * 0.5F * kS};
    const std::shared_ptr<const Material> grass = assets_.palette->Get(kGrass, Finish::Matte, Pattern::Grass);
    const std::shared_ptr<const Material> path = assets_.palette->Get(kPavement, Finish::Matte, Pattern::Paving);
    statics_.push_back({.mesh = assets_.cube.get(),
                        .transform = {.position = center,
                                      .rotationDegrees = vec3(0.0F),
                                      .scale = {widthMeters * kS, 0.15F * kS,
                                                depthMeters * kS}},
                        .material = grass});
    vec3 pathScale{2.0F * kS, 0.17F * kS, along * kS};
    if (alongX) {
        pathScale = {along * kS, 0.17F * kS, 2.0F * kS};
    }
    statics_.push_back({.mesh = assets_.cube.get(),
                        .transform = {.position = center,
                                      .rotationDegrees = vec3(0.0F),
                                      .scale = pathScale},
                        .material = path});
    // A few trees, and benches along the path.
    const int trees = static_cast<int>(random.UniformInt(4, 7));
    for (int tree = 0; tree < trees; ++tree) {
        const float alongT =
            (static_cast<float>(random.UniformInt(0, 100)) / 100.0F - 0.5F) * (along - 4.0F);
        const float side = tree % 2 == 0 ? 1.0F : -1.0F;
        const float acrossT =
            side * (3.0F + (static_cast<float>(random.UniformInt(0, 100)) /
                            100.0F * (across * 0.5F - 5.0F)));
        const vec3 offset =
            alongX ? vec3(alongT, 0.0F, acrossT) : vec3(acrossT, 0.0F, alongT);
        AddStaticModel(Prop(PropKind::Tree), center + (offset * kS),
                       static_cast<float>(random.UniformInt(0, 359)));
    }
    for (const float alongB : {-6.0F, 6.0F}) {
        const vec3 offset =
            alongX ? vec3(alongB, 0.0F, 1.6F) : vec3(1.6F, 0.0F, alongB);
        AddStaticModel(Prop(PropKind::Bench), center + (offset * kS), 180.0F);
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
            streetLamps_.push_back(base + (facing * kStreetLampBulb.z) +
                                   vec3{0.0F, kStreetLampBulb.y, 0.0F});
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
        statics_.push_back({.mesh = mesh,
                            .transform = item.transform,
                            .material = item.glows ? assets_.palette->GetGlowing(item.color, item.color * kGlow, item.finish)
                                                   : assets_.palette->Get(item.color, item.finish, item.pattern)});
    }
}

std::shared_ptr<const Material> CityView::PartMaterial(const PropPart& part,
                                                       vec3 tint) const {
    const vec3 color = part.tinted ? tint : part.color;
    const Finish finish = part.glass ? Finish::Gloss : part.finish;
    return part.glows ? assets_.palette->GetGlowing(color, color * kGlow, finish)
                      : assets_.palette->Get(color, finish);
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
