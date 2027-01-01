// REQ-357
#include "StoredBoxes.hpp"

#include <algorithm>
#include <cstddef>

namespace mechapunk {

void NumberBoxes(CartonLoad& load, sim::EntityId place, const sim::StockCounts& stock) {
    for (std::size_t index = 0; index < stock.size(); ++index) {
        const auto kind = static_cast<sim::ItemKind>(index);
        std::int64_t number = 0;
        if (kind == sim::ItemKind::Bottle) {
            for (PlacedBottle& bottle : load.bottles) {
                bottle.share = {.place = place, .number = number, .first = number, .units = 1};
                ++number;
            }
        }
        const std::int64_t before = number;
        const std::int64_t left = std::max<std::int64_t>(0, stock.at(index) - before);
        const std::int64_t boxes = std::ranges::count(load.cartons, kind, &PlacedCarton::kind);
        const bool all = boxes == CartonsOf(kind, left);
        std::int64_t first = before;
        std::int64_t at = 0;
        for (PlacedCarton& carton : load.cartons) {
            if (carton.kind != kind) {
                continue;
            }
            // Without an open one the last has what is left.
            const std::int64_t end = all ? std::min(before + left, first + (carton.open > 0 ? carton.open : InCarton(kind)))
                                         : before + (left * (at + 1) / boxes);
            carton.share = {.place = place, .number = number, .first = first, .units = end - first};
            first = end;
            ++number;
            ++at;
        }
    }
}

std::vector<SeenBox> SeenBoxesOf(const CartonLoad& load, std::uint32_t floor) {
    std::vector<SeenBox> boxes;
    const auto add = [&](const BoxShare& share, sim::ItemKind kind, const glm::vec3& position, float yaw, Ornament ornament) {
        if (share.place.IsValid()) {
            boxes.push_back({.id = {.place = share.place, .kind = kind, .number = share.number},
                             .first = share.first,
                             .units = share.units,
                             .position = position,
                             .yawDegrees = yaw,
                             .ornament = ornament});
        }
    };
    for (const PlacedCarton& carton : load.cartons) {
        if (carton.kind && carton.floor == floor) {
            add(carton.share, *carton.kind, carton.position, carton.yawDegrees, carton.open > 0 ? Ornament::CartonOpen : Ornament::Carton);
        }
    }
    for (const PlacedBottle& bottle : load.bottles) {
        if (bottle.floor == floor) {
            add(bottle.share, sim::ItemKind::Bottle, bottle.position, 0.0F, Ornament::Bottle);
        }
    }
    return boxes;
}

std::optional<float> EntryOfBox(const Ray& ray, const SeenBox& box, float unit) {
    // An open carton is met as the closed one: its flaps hang out.
    const ModelSize size = ModelSizeOf(box.ornament == Ornament::Bottle ? Ornament::Bottle : Ornament::Carton);
    const glm::vec3 half{size.width * 0.5F * unit, 0.0F, size.depth * 0.5F * unit};
    const Ray turned{.origin = TurnedBy(ray.origin - box.position, -box.yawDegrees), .direction = TurnedBy(ray.direction, -box.yawDegrees)};
    return EntryOf(turned, {.minimum = -half, .maximum = half + glm::vec3{0.0F, size.height * unit, 0.0F}});
}

}  // namespace mechapunk
