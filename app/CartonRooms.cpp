// REQ-329
#include "CartonRooms.hpp"

#include <algorithm>
#include <cstddef>
#include <functional>
#include <iterator>
#include <optional>

#include <glm/geometric.hpp>

#include "ShelfGoods.hpp"
#include "StoredBoxes.hpp"
#include "mechapunk/sim/Venues.hpp"

namespace mechapunk {
namespace {

// The most pallets a room gets: what customs has would fill a hall.
constexpr std::size_t kMostPallets = 40;
// A shop or a bar keeps its floor for its guests.
constexpr std::size_t kSellersPallets = 4;

// The machine hall of a building, where the goods of all its makers stand: a
// factory's offices made them in older cities (REQ-324). None in a building of
// offices alone, where each room keeps its own.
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
        std::ranges::move(more.bottles, std::back_inserter(load.bottles));
    };
    const auto lay = [&](const RoomPlan& plan, std::size_t people, std::uint32_t at, std::span<const NavPoint> way, std::size_t most) {
        const InteriorRead& read = replan.reads.at(replan.floorRead.at(at));
        std::vector<KitPiece> pieces = read.pieces;
        std::ranges::copy_if(massing, std::back_inserter(pieces), &KitPiece::door);
        const float top = (static_cast<float>(at) * read.params.floorHeight) + read.params.slabThickness;
        // Clear of every place; of the spare ones only where there is room, or
        // the goods would not be seen at all. REQ-358
        const std::vector<LabRect> drawn = DrawnFloorOf(building, at);
        std::vector<LoadedPallet> clear = FloorPallets(plan, plan.spots.size(), pieces, way, drawn, at, top, most);
        return clear.empty() ? FloorPallets(plan, people, pieces, way, drawn, at, top, most) : clear;
    };
    const auto roomOf = [&](std::uint64_t id) { return std::ranges::find(building.rooms, sim::EntityId{id}, &sim::Room::id); };
    // Only makers' goods stand in the hall: a bar in a shed has its own, and
    // so has an office.
    const auto made = [&](std::uint64_t id) {
        const auto room = roomOf(id);
        return room != building.rooms.end() && SharesStore(*room);
    };
    const bool anyMade = std::ranges::any_of(goods.rooms, [&](const auto& each) { return made(each.first); });
    const std::optional<Hall> hall = anyMade ? HallOf(replan) : std::nullopt;
    if (hall && hall->floor <= floor) {
        sim::StockCounts all{};
        for (const auto& [id, stock] : goods.rooms) {
            if (made(id)) {
                std::ranges::transform(all, stock, all.begin(), std::plus{});
            }
        }
        // A shed is its hall: its robots work there.
        const auto inside = std::ranges::find_if(rooms, [&](const RoomPlan& each) { return hall->floor == floor && each.unit == hall->plan.unit; });
        const auto room = inside != rooms.end() ? std::ranges::find(building.rooms, inside->room, &sim::Room::id) : building.rooms.end();
        CartonLoad pooled = CartonsOnFloor(room != building.rooms.end()
                                               ? lay(*inside, room->capacity, floor, WayOutOf(replan, floor, *inside, inside->spots.size()), kMostPallets)
                                               : lay(hall->plan, 0, hall->floor, {}, kMostPallets),
                                           all);
        NumberBoxes(pooled, building.id, all);
        add(std::move(pooled));
    }
    if (floor >= replan.floorRead.size()) {
        return load;
    }
    for (const RoomPlan& plan : rooms) {
        const auto room = roomOf(plan.room.value);
        const auto store = std::ranges::find(goods.rooms, plan.room.value, [](const auto& each) { return each.first; });
        const auto empties = std::ranges::find(goods.empties, plan.room.value, [](const auto& each) { return each.first; });
        const bool own = store != goods.rooms.end() && !(hall && made(plan.room.value));
        const bool depot = empties != goods.empties.end();
        if (room == building.rooms.end() || (!own && !depot)) {
            continue;
        }
        // The room's free places: makers' goods may stand in it already, when
        // it took over their hall.
        const auto pallets = [&](std::size_t most) {
            std::vector<LoadedPallet> free = lay(plan, room->capacity, floor, WayOutOf(replan, floor, plan, plan.spots.size()), kMostPallets);
            std::erase_if(free, [&](const LoadedPallet& one) {
                return std::ranges::any_of(load.pallets, [&](const LoadedPallet& other) {
                    return other.floor == one.floor && glm::distance(other.top, one.top) < 0.1F;
                });
            });
            free.resize(std::min(free.size(), most));
            return free;
        };
        const LabRect rect{plan.minimum.x, plan.maximum.x, plan.minimum.z, plan.maximum.z};
        const std::vector<KitPiece>& pieces = replan.reads.at(replan.floorRead.at(floor)).pieces;
        std::vector<PlacedCarton> shelves = ShelfPlaces(pieces, rect, floor);
        if (depot) {
            const std::int64_t shelved = std::clamp<std::int64_t>(empties->second, 0, std::ssize(shelves));
            add({.cartons = {shelves.begin(), shelves.begin() + shelved}, .pallets = {}, .bottles = {}});
            shelves.erase(shelves.begin(), shelves.begin() + shelved);
            if (empties->second > shelved) {
                add(EmptyCartons(pallets(kMostPallets), empties->second - shelved));
            }
        }
        if (!own) {
            continue;
        }
        // On the room's own shelves first, then in its stock room; only in a
        // room without one does what is left stand on pallets. What finds no
        // place is in the boxes that did: each stands for several then.
        // REQ-356
        sim::StockCounts left = store->second;
        CartonLoad mine = FillBackBars(pieces, rect, floor, left);
        const auto put = [&](CartonLoad more) {
            std::ranges::move(more.cartons, std::back_inserter(mine.cartons));
            std::ranges::move(more.pallets, std::back_inserter(mine.pallets));
        };
        put(FillShelves(shelves, left));
        if (plan.store) {
            const LabRect stock{plan.store->minimum.x, plan.store->maximum.x, plan.store->minimum.z, plan.store->maximum.z};
            put(FillShelves(ShelfPlaces(pieces, stock, floor), left));
        } else if (std::ranges::any_of(left, [](std::int64_t units) { return units > 0; })) {
            const bool sells = sim::IsVenue(room->kind);
            put(CartonsOnFloor(pallets(sells ? kSellersPallets : kMostPallets), left));
        }
        NumberBoxes(mine, room->id, store->second);
        add(std::move(mine));
    }
    return load;
}

}  // namespace mechapunk
