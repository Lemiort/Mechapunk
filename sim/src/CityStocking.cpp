// The stream a city's stock is drawn from and the first stocking of a city
// (task P, step P2b), by the targets of TradeStock.cpp (REQ-322).

#include "mechapunk/sim/Items.hpp"

#include <algorithm>
#include <cstdint>
#include <unordered_map>
#include <utility>

#include "TradeRules.hpp"
#include "mechapunk/sim/Random.hpp"
#include "mechapunk/sim/World.hpp"
#include "mechapunk/sim/architect/RoomUnits.hpp"

namespace mechapunk::sim {
namespace {

// The stream a city's stock is drawn from. 11 is free; 7 is used twice
// already, so no other stream number is copied (task P, step P2b).
constexpr std::uint64_t kItemStream = 11;

}  // namespace

// REQ-106
void StockCity(WorldState& state, std::uint64_t seed) {
    Pcg32 random = Pcg32::FromSeed(seed, kItemStream);
    const ItemSettings& cfg = state.settings.items;

    // The quality of one new item: 5% junk, 80% plain, 10% fine, 4%
    // superior, 1% exceptional. Every stock item is of its kind's first
    // material (the design section), so only the quality is drawn.
    const auto drawQuality = [&random] {
        const std::uint32_t roll = random.UniformInt(0, 99);
        if (roll < 5) {
            return Quality::Junk;
        }
        if (roll < 85) {
            return Quality::Plain;
        }
        if (roll < 95) {
            return Quality::Fine;
        }
        if (roll < 99) {
            return Quality::Superior;
        }
        return Quality::Exceptional;
    };

    // Buildings and their rooms are sorted by id and the rooms of a building
    // are walked in order, so the ids allocated below grow and `items` stays
    // sorted by id, and the draws fall in the same order on every machine.
    const auto make = [&](ItemKind kind, const Room& room, Quality quality) {
        Item item;
        item.id = state.itemIds.Allocate();
        item.kind = kind;
        item.material = RulesOf(kind).materials[0];
        item.quality = quality;
        item.condition = 1000;
        item.owner = room.owner;
        item.place = ItemPlace::Room;
        item.where = room.id;
        return item;
    };
    // One stack of `count` identical items, when there is anything to stock.
    const auto addStack = [&](ItemKind kind, std::uint64_t count,
                              const Room& room) {
        if (count == 0) {
            return;
        }
        Item item = make(kind, room, drawQuality());
        item.count = static_cast<std::uint32_t>(count);
        state.items.push_back(std::move(item));
    };
    // One item of its own.
    const auto addOne = [&](ItemKind kind, const Room& room, Quality quality) {
        state.items.push_back(make(kind, room, quality));
    };

    const auto addAll = [&](const GoodTarget& target, const Room& room) {
        if (RulesOf(target.good.kind).stacks) {
            addStack(target.good.kind, static_cast<std::uint64_t>(target.count), room);
            return;
        }
        for (std::int64_t n = 0; n < target.count; ++n) {
            addOne(target.good.kind, room, drawQuality());
            state.items.back().design = target.good.design;
        }
    };

    // The robots of each home, for what only a home that is lived in has.
    std::unordered_map<std::uint64_t, std::uint64_t> residents;
    for (const Robot& robot : state.robots) {
        residents.try_emplace(robot.apartment.value, robot.id.value);
    }
    for (const Building& building : state.city.buildings) {
        const auto shelves = ShopShelvesOf(building);
        for (const Room& room : building.rooms) {
            if (room.kind == RoomKind::Apartment) {
                for (GoodTarget target : HomeTargetsOf(cfg, room)) {
                    if (target.good.kind == ItemKind::Battery) {
                        continue;  // Robots buy their own.
                    }
                    if (target.good.kind == ItemKind::Snack || target.good.kind == ItemKind::Coolant) {
                        // From none to full, by who lives there, so the city
                        // does not go shopping all at once.
                        const auto lives = residents.find(room.id.value);
                        target.count = lives == residents.end()
                                           ? 0
                                           : static_cast<std::int64_t>(lives->second % static_cast<std::uint64_t>(target.count + 1));
                    }
                    addAll(target, room);
                }
                continue;
            }
            const auto found = std::ranges::find(shelves, room.id, [](const auto& each) { return each.first; });
            for (GoodTarget target : TargetsOf(cfg, room, found != shelves.end() ? found->second : 0)) {
                // Big shops from half to full, by their ids, so they do not
                // order all at once. REQ-335
                target.count = target.least + ((target.count - target.least) * static_cast<std::int64_t>(50 + (room.id.value % 51)) / 100);
                addAll(target, room);
            }
            if (room.kind == RoomKind::BlackMarket) {
                // The junk trade: knives, pipes and junk batteries.
                for (std::int32_t n = 0; n < 3; ++n) {
                    addOne(ItemKind::Knife, room, drawQuality());
                }
                for (std::int32_t n = 0; n < 5; ++n) {
                    addOne(ItemKind::Pipe, room, drawQuality());
                }
                for (std::int32_t n = 0; n < 3; ++n) {
                    addOne(ItemKind::Battery, room, Quality::Junk);
                }
            }
        }
    }
}

}  // namespace mechapunk::sim