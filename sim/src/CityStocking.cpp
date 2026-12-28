// The stream a city's stock is drawn from, the tool one shift seat of a
// workplace keeps, and the first stocking of a city (task P, step P2b).
// It moved out of Items.cpp unchanged to keep the items module small.

#include "mechapunk/sim/Items.hpp"

#include <cstdint>
#include <optional>
#include <string_view>
#include <utility>

#include "CityWorkplaceTypes.hpp"
#include "mechapunk/sim/Random.hpp"
#include "mechapunk/sim/World.hpp"

namespace mechapunk::sim {
namespace {

// The stream a city's stock is drawn from. 11 is free; 7 is used twice
// already, so no other stream number is copied (task P, step P2b).
constexpr std::uint64_t kItemStream = 11;

// The tool one shift seat of a workplace keeps, by the type's workspace name
// (kWorkplaceTypes): the foundry's Smelting Bay a welder, the assembly
// line's Assembly Cell and the repair shop's Service Bay a wrench, the data
// farm's Server Hall a scanner. The corp tower's Office Floor and the noodle
// bar's Kitchen keep no tool. There is one RoomKind::Workspace for every
// industry: the industry is the room's name, which starts with its type's
// `workspace`.
std::optional<ItemKind> ToolOf(std::string_view workspace) {
    if (workspace == "Smelting Bay") {
        return ItemKind::Welder;
    }
    if (workspace == "Assembly Cell" || workspace == "Service Bay") {
        return ItemKind::Wrench;
    }
    if (workspace == "Server Hall") {
        return ItemKind::Scanner;
    }
    return std::nullopt;
}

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

    for (const Building& building : state.city.buildings) {
        for (const Room& room : building.rooms) {
            switch (room.kind) {
                case RoomKind::Apartment: {
                    // The crockery at home, owned by the apartment's owner.
                    const std::uint64_t sleepers = Sleeps(room.apartmentClass);
                    addStack(ItemKind::Plate, cfg.homePlates * sleepers, room);
                    addStack(ItemKind::Cup, cfg.homeCups * sleepers, room);
                    break;
                }
                case RoomKind::Bar:
                    // Cups and bottles by the seat, the bottle pouring
                    // `drinksPerBottle` when it is opened (step P5).
                    addStack(ItemKind::Cup,
                             static_cast<std::uint64_t>(cfg.cupsPerSeat) *
                                 room.capacity,
                             room);
                    addStack(ItemKind::Bottle,
                             static_cast<std::uint64_t>(cfg.bottlesPerSeat) *
                                 room.capacity,
                             room);
                    break;
                case RoomKind::Diner:
                    addStack(ItemKind::Plate,
                             static_cast<std::uint64_t>(cfg.platesPerSeat) *
                                 room.capacity,
                             room);
                    addStack(ItemKind::Meal,
                             static_cast<std::uint64_t>(cfg.mealsPerSeat) *
                                 room.capacity,
                             room);
                    break;
                case RoomKind::Shop:
                    // The goods a shop stocks, `shopGoods` of each kind; the
                    // batteries are single items, the rest are stacks.
                    addStack(ItemKind::Snack,
                             static_cast<std::uint64_t>(cfg.shopGoods), room);
                    addStack(ItemKind::Coolant,
                             static_cast<std::uint64_t>(cfg.shopGoods), room);
                    addStack(ItemKind::Plate,
                             static_cast<std::uint64_t>(cfg.shopGoods), room);
                    addStack(ItemKind::Cup,
                             static_cast<std::uint64_t>(cfg.shopGoods), room);
                    for (std::int64_t n = 0; n < cfg.shopGoods; ++n) {
                        addOne(ItemKind::Battery, room, drawQuality());
                    }
                    break;
                case RoomKind::Clinic:
                    // Scanners as the clinic's tools, one per seat.
                    for (std::uint32_t seat = 0; seat < room.capacity; ++seat) {
                        addOne(ItemKind::Scanner, room, drawQuality());
                    }
                    break;
                case RoomKind::BlackMarket:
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
                    break;
                case RoomKind::Workspace: {
                    // One tool of its kind per shift seat, the tool of the
                    // industry this workspace belongs to.
                    for (const city_build::WorkplaceType& type :
                         city_build::kWorkplaceTypes) {
                        if (!room.name.starts_with(type.workspace)) {
                            continue;
                        }
                        const std::optional<ItemKind> tool =
                            ToolOf(type.workspace);
                        if (tool) {
                            for (std::uint32_t seat = 0;
                                 seat < room.capacity; ++seat) {
                                addOne(*tool, room, drawQuality());
                            }
                        }
                        break;
                    }
                    break;
                }
                case RoomKind::SiteOffice:
                    for (std::uint32_t seat = 0; seat < room.capacity; ++seat) {
                        addOne(ItemKind::Wrench, room, drawQuality());
                    }
                    break;
                case RoomKind::PoliceStation:
                    // The officers' batons are the station's.
                    for (std::uint32_t seat = 0; seat < room.capacity; ++seat) {
                        addOne(ItemKind::Baton, room, drawQuality());
                    }
                    break;
                // Charging bays, repair shops, arcades, cinemas, theaters, crew
                // rooms, vacant stores and civic rooms keep no stock.
                case RoomKind::Cinema:
                case RoomKind::Theater:
                case RoomKind::ChargingBay:
                case RoomKind::RepairShop:
                case RoomKind::Arcade:
                case RoomKind::CrewRoom:
                case RoomKind::VacantStore:
                case RoomKind::CivicOffice:
                case RoomKind::StationHall:
                case RoomKind::Square:
                    break;
            }
        }
    }
}

}  // namespace mechapunk::sim