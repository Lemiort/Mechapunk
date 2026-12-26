// What the mouse picks in the city view: a ray against the robots'
// markers, the open floor's room tiles and each building's lot box,
// chosen by PickChoice.hpp (task S4a: buildings stand on their own lots, so the
// pick box is the lot on the ground).

#include "CityView.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <optional>
#include <utility>

#include "CityViewInternal.hpp"
#include "PickChoice.hpp"

namespace mechapunk {

std::optional<Pick> CityView::PickAt(const Ray& ray) const {
    // The nearest thing of one kind.
    struct Nearest {
        std::optional<float> distance;
        Pick pick;
        void Consider(float at, const Pick& candidate) {
            if (at >= 0.0F && (!distance || at < *distance)) {
                distance = at;
                pick = candidate;
            }
        }
    };
    // Of robots close together, the one the ray passes nearest to the middle of.
    Nearest robots;
    float robotMiss = 0.0F;
    Nearest rooms;
    Nearest buildings;
    // Slab test: distance along the ray to where it enters `box`.
    const auto hitBox = [&](const Box& box) -> std::optional<float> {
        float enter = 0.0F;
        float exit = std::numeric_limits<float>::max();
        for (int axis = 0; axis < 3; ++axis) {
            const float origin = ray.origin[axis];
            const float direction = ray.direction[axis];
            if (std::abs(direction) < 1e-6F) {
                if (origin < box.minimum[axis] || origin > box.maximum[axis]) {
                    return std::nullopt;
                }
                continue;
            }
            float nearSide = (box.minimum[axis] - origin) / direction;
            float farSide = (box.maximum[axis] - origin) / direction;
            if (nearSide > farSide) {
                std::swap(nearSide, farSide);
            }
            enter = std::max(enter, nearSide);
            exit = std::min(exit, farSide);
            if (enter > exit) {
                return std::nullopt;
            }
        }
        return enter;
    };

    for (const Marker& marker : robotMarkers_) {
        const vec3 offset = ray.origin - marker.position;
        const float b = glm::dot(offset, ray.direction);
        const float c = glm::dot(offset, offset) - (marker.radius * marker.radius);
        const float discriminant = (b * b) - c;
        if (discriminant >= 0.0F) {
            const float distance = -b - std::sqrt(discriminant);
            const float miss = (marker.radius * marker.radius) - discriminant;
            const float apart = robots.distance ? distance - *robots.distance : 0.0F;
            if (distance >= 0.0F && (!robots.distance || apart < -2.0F * marker.radius ||
                                     (apart < 2.0F * marker.radius && miss < robotMiss))) {
                robots = {.distance = distance, .pick = {.robot = marker.id}};
                robotMiss = miss;
            }
        }
    }
    for (const Tile& tile : roomTiles_) {
        if (const auto distance = hitBox(tile.box)) {
            const auto room = rooms_.Find(tile.room);
            rooms.Consider(*distance,
                           {.building = room ? room->building->id : sim::EntityId{},
                            .room = tile.room});
        }
    }
    for (const auto& [id, shape] : shapes_) {
        // Each building's pick box is its own lot on the ground (S4a).
        // REQ-124
        const vec3 half{shape.halfWidth, 0.0F, shape.halfDepth};
        // The open building is cut away above the floor being viewed, so its
        // rooms and robots are not hidden behind its full height.
        const float height =
            id == openBuilding_.value
                ? (static_cast<float>(openFloor_) * kFloorHeight) + (kSlabMeters * kS)
                : shape.height;
        const Box box{.minimum = shape.center - half,
                      .maximum = shape.center + half + vec3{0.0F, height, 0.0F}};
        if (const auto distance = hitBox(box)) {
            buildings.Consider(*distance + (0.01F * kS), {.building = sim::EntityId{id}});
        }
    }
    switch (ChoosePick(robots.distance, rooms.distance, buildings.distance, 0.5F * kS)) {
        case PickKind::Robot:
            return robots.pick;
        case PickKind::Room:
            return rooms.pick;
        case PickKind::Building:
            return buildings.pick;
        case PickKind::None:
            break;
    }
    return std::nullopt;
}

}  // namespace mechapunk