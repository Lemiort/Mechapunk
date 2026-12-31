// REQ-329
#include "CartonRooms.hpp"

#include <algorithm>
#include <cstddef>
#include <functional>
#include <iterator>
#include <optional>

namespace mechapunk {
namespace {

// The most pallets a room gets: what customs has would fill a hall.
constexpr std::size_t kMostPallets = 40;

// The machine hall of a building, where the goods of all its makers stand: a
// factory's rooms are cut from the offices before its hall. None in a building
// of offices alone, where each room keeps its own.
struct Hall {
    std::uint32_t floor{};
    RoomPlan plan;
};

std::optional<Hall> HallOf(const InteriorReplan& replan) {
    for (std::uint32_t floor = 0; floor < replan.floorRead.size(); ++floor) {
        const LabFloorPlan* plan = FloorPlanOf(replan, floor);
        if (plan == nullptr) {
            continue;
        }
        const auto unit = std::ranges::find_if(plan->units, [](const LabUnit& each) {
            return each.kind == LabSpace::Production || each.kind == LabSpace::Workshop;
        });
        if (unit != plan->units.end()) {
            const auto index = static_cast<std::uint32_t>(std::distance(plan->units.begin(), unit));
            const LabRect rect = UnitRectOf(replan, floor, index);
            return Hall{.floor = floor,
                        .plan = {.room = {}, .unit = index, .minimum = {rect.x0, 0.0F, rect.z0}, .maximum = {rect.x1, kWallHeightMeters, rect.z1}, .spots = {}}};
        }
    }
    return std::nullopt;
}

}  // namespace

CartonLoad CartonsInRooms(const sim::Building& building, const InteriorReplan& replan, std::span<const KitPiece> massing,
                          std::span<const RoomPlan> rooms, std::uint32_t floor, const StoredGoods& goods) {
    CartonLoad load;
    const auto add = [&](CartonLoad more) {
        std::ranges::move(more.cartons, std::back_inserter(load.cartons));
        std::ranges::move(more.pallets, std::back_inserter(load.pallets));
    };
    const auto lay = [&](const RoomPlan& plan, std::size_t people, std::uint32_t at, std::span<const NavPoint> way) {
        const InteriorRead& read = replan.reads.at(replan.floorRead.at(at));
        std::vector<KitPiece> pieces = read.pieces;
        std::ranges::copy_if(massing, std::back_inserter(pieces), &KitPiece::door);
        const float top = (static_cast<float>(at) * read.params.floorHeight) + read.params.slabThickness;
        return FloorPallets(plan, people, pieces, way, DrawnFloorOf(building, at), at, top, kMostPallets);
    };
    const std::optional<Hall> hall = goods.rooms.empty() ? std::nullopt : HallOf(replan);
    if (hall && hall->floor <= floor) {
        sim::StockCounts all{};
        for (const auto& [id, stock] : goods.rooms) {
            std::ranges::transform(all, stock, all.begin(), std::plus{});
        }
        // A shed is its hall: its robots work there.
        const auto inside = std::ranges::find_if(rooms, [&](const RoomPlan& each) { return hall->floor == floor && each.unit == hall->plan.unit; });
        const auto room = inside != rooms.end() ? std::ranges::find(building.rooms, inside->room, &sim::Room::id) : building.rooms.end();
        add(CartonsOnFloor(room != building.rooms.end()
                               ? lay(*inside, room->capacity, floor, WayOutOf(replan, floor, *inside, inside->spots.size()))
                               : lay(hall->plan, 0, hall->floor, {}),
                           all));
    }
    if (floor >= replan.floorRead.size()) {
        return load;
    }
    for (const RoomPlan& plan : rooms) {
        const auto room = std::ranges::find(building.rooms, plan.room, &sim::Room::id);
        const auto store = std::ranges::find(goods.rooms, plan.room.value, [](const auto& each) { return each.first; });
        const auto empties = std::ranges::find(goods.empties, plan.room.value, [](const auto& each) { return each.first; });
        const bool own = store != goods.rooms.end() && !hall;
        if (room == building.rooms.end() || (!own && empties == goods.empties.end())) {
            continue;
        }
        const std::vector<LoadedPallet> pallets = lay(plan, room->capacity, floor, WayOutOf(replan, floor, plan, plan.spots.size()));
        add(own ? CartonsOnFloor(pallets, store->second) : EmptyCartons(pallets, empties->second));
    }
    return load;
}

}  // namespace mechapunk
