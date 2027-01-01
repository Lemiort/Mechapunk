// What the mouse picks in the city view: a ray against the robots'
// markers, the cars of trains, the open floor's boxes of goods and room tiles and each building's lot box,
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
#include "TrainPick.hpp"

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
    std::optional<TrainCar> robotAboard;
    Nearest cars;
    Nearest boxes;
    Nearest rooms;
    Nearest buildings;

    const auto frameOf = [](const DrawnCar& drawn) {
        return PropFrame{.origin = drawn.pose.position, .forward = drawn.pose.forward};
    };
    const auto carRound = [&](vec3 point) -> std::optional<TrainCar> {
        const auto found = std::ranges::find_if(
            drawnCars_, [&](const DrawnCar& drawn) { return InsideCar(point, frameOf(drawn), kS, drawn.box); });
        return found != drawnCars_.end() ? std::optional{found->car} : std::nullopt;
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
                // Through a car's window the car is meant, until it or the
                // robot in it is selected.
                // REQ-342
                const std::optional<TrainCar> aboard = carRound(marker.position);
                if (aboard && aboard != selectedCar_ && marker.id != selectedRobot_) {
                    continue;
                }
                robotAboard = aboard;
                robots = {.distance = distance, .pick = {.robot = marker.id}};
                robotMiss = miss;
            }
        }
    }
    for (const DrawnCar& drawn : drawnCars_) {
        // The robot's own car does not hide it.
        if (robotAboard == drawn.car) {
            continue;
        }
        // Cars are drawn a little way into a tunnel, where the street hides them.
        const auto distance = EntryOfCar(ray, frameOf(drawn), kS, drawn.box);
        const vec3 at = ray.origin + (ray.direction * distance.value_or(0.0F));
        const bool intercity = IsIntercity(drawn.car);
        if (distance && (intercity ? at.z < tunnelMouth_ * kS : SeenBelow(underground_, at, belowOpen_))) {
            // The open station stays open round its train. REQ-344
            const bool inside = intercity && openBuilding_ == city_.centre->station;
            cars.Consider(*distance, {.building = inside ? openBuilding_ : sim::EntityId{}, .car = drawn.car});
        }
    }
    // REQ-357
    if (interior_ && interior_->building == openBuilding_.value) {
        for (const SeenBox& box : interior_->boxes) {
            if (const auto distance = EntryOfBox(ray, box, kS)) {
                boxes.Consider(*distance, {.building = openBuilding_, .box = box.id});
            }
        }
    }
    for (const Tile& tile : roomTiles_) {
        if (const auto distance = EntryOf(ray, tile.box)) {
            const auto room = rooms_.Find(tile.room);
            rooms.Consider(*distance,
                           {.building = room ? room->building->id : sim::EntityId{},
                            .room = tile.room});
        }
    }
    for (const auto& [id, shape] : shapes_) {
        // Each building's pick box is its own lot on the ground (S4a).
        // REQ-124
        // The open building is cut away above the floor being viewed, so its
        // rooms and robots are not hidden behind its full height.
        const float height =
            id == openBuilding_.value
                ? (static_cast<float>(openFloor_) * kFloorHeight) + (kSlabMeters * kS)
                : shape.height;
        const WorldBox box = LotBox(shape.center, shape.halfWidth, shape.halfDepth, shape.facing, height);
        if (const auto distance = EntryOf(ray, box)) {
            buildings.Consider(*distance + (0.01F * kS), {.building = sim::EntityId{id}});
        }
    }
    switch (ChoosePick(robots.distance, cars.distance, boxes.distance, rooms.distance, buildings.distance, 0.5F * kS)) {
        case PickKind::Robot:
            return robots.pick;
        case PickKind::Train:
            return cars.pick;
        case PickKind::Box:
            return boxes.pick;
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