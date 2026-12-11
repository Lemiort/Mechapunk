// The rules of every item kind and what they answer: wear, price and the
// name the game shows, plus the ItemIndex of where the city's items are and
// the first stocking of a city (task P, steps P1 and P2b). The numbers are
// the design's tables, fixed here because they are the game's shape, not
// tunables.

#include "mechapunk/sim/Items.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <optional>
#include <string>
#include <utility>

#include "CityWorkplaceTypes.hpp"
#include "mechapunk/sim/Random.hpp"
#include "mechapunk/sim/World.hpp"

namespace mechapunk::sim {
namespace {

// How much a material multiplies wear, in integer percents, in Material's
// order: glass 2, ceramic 1.5, plastic 1, steel 0.5, copper 0.7, carbon 0.6,
// synthfood 1.
constexpr std::array<std::int32_t, 7> kMaterialWearPercent{
    100,  // Plastic
    200,  // Glass
    150,  // Ceramic
    50,   // Steel
    70,   // Copper
    60,   // Carbon
    100,  // Synthfood
};

// What a quality multiplies price and wear, in integer percents, in Quality's
// order.
constexpr std::array<std::int32_t, 6> kQualityPricePercent{50,  100, 150,
                                                           200, 300, 500};
constexpr std::array<std::int32_t, 6> kQualityWearPercent{200, 100, 80,
                                                          60,  40,  25};

// The rules of every kind, in ItemKind's order. A kind with fewer materials
// repeats its first, so an unused slot is a harmless duplicate;
// `materialCount` says how many are real.
constexpr std::array<ItemRules, 16> kItemRules{{
    // name, stacks, materials, count, base price, wear per use
    {"plate",
     true,
     {Material::Ceramic, Material::Plastic, Material::Steel},
     3,
     4,
     3},
    {"cup",
     true,
     {Material::Glass, Material::Ceramic, Material::Plastic},
     3,
     3,
     5},
    {"bottle",
     true,
     {Material::Glass, Material::Glass, Material::Plastic},
     2,
     6,
     0},
    {"meal",
     true,
     {Material::Synthfood, Material::Synthfood, Material::Synthfood},
     1,
     5,
     0},
    {"snack",
     true,
     {Material::Synthfood, Material::Synthfood, Material::Synthfood},
     1,
     2,
     0},
    {"coolant",
     true,
     {Material::Plastic, Material::Plastic, Material::Plastic},
     1,
     3,
     0},
    {"battery",
     false,
     {Material::Copper, Material::Carbon, Material::Carbon},
     2,
     60,
     5},
    {"wrench",
     false,
     {Material::Steel, Material::Steel, Material::Steel},
     1,
     25,
     4},
    {"welder",
     false,
     {Material::Steel, Material::Copper, Material::Copper},
     2,
     80,
     4},
    {"scanner",
     false,
     {Material::Carbon, Material::Carbon, Material::Carbon},
     1,
     120,
     2},
    {"baton",
     false,
     {Material::Carbon, Material::Steel, Material::Steel},
     2,
     30,
     10},
    {"knife",
     false,
     {Material::Steel, Material::Steel, Material::Steel},
     1,
     20,
     10},
    {"pipe",
     false,
     {Material::Steel, Material::Steel, Material::Steel},
     1,
     5,
     10},
    {"pistol",
     false,
     {Material::Steel, Material::Steel, Material::Steel},
     1,
     300,
     10},
    {"bag",
     false,
     {Material::Plastic, Material::Plastic, Material::Plastic},
     1,
     1,
     0},
    {"parcel",
     false,
     {Material::Plastic, Material::Plastic, Material::Plastic},
     1,
     1,
     0},
}};

// The names of the enums, in each enum's order.
constexpr std::array<std::string_view, 7> kMaterialNames{
    "plastic", "glass", "ceramic", "steel", "copper", "carbon", "synthfood"};
constexpr std::array<std::string_view, 6> kQualityNames{
    "junk", "plain", "fine", "superior", "exceptional", "masterwork"};
constexpr std::array<std::string_view, 3> kItemPlaceNames{"room", "held",
                                                          "inside"};

}  // namespace

const ItemRules& RulesOf(ItemKind kind) noexcept {
    return kItemRules[static_cast<std::size_t>(kind)];
}

std::string_view ItemKindName(ItemKind kind) noexcept {
    return RulesOf(kind).name;
}

std::string_view MaterialName(Material material) noexcept {
    return kMaterialNames[static_cast<std::size_t>(material)];
}

std::string_view QualityName(Quality quality) noexcept {
    return kQualityNames[static_cast<std::size_t>(quality)];
}

std::string_view ItemPlaceName(ItemPlace place) noexcept {
    return kItemPlaceNames[static_cast<std::size_t>(place)];
}

std::int32_t WearOf(const Item& item) {
    const std::int32_t wear = RulesOf(item.kind).wearPerUse;
    if (wear == 0) {
        return 0;
    }
    const std::int32_t value =
        wear * kMaterialWearPercent[static_cast<std::size_t>(item.material)] *
        kQualityWearPercent[static_cast<std::size_t>(item.quality)] / 10000;
    // A kind that wears always wears at least 1, however fine its making.
    return value < 1 ? 1 : value;
}

std::int64_t PriceOf(const Item& item) {
    return static_cast<std::int64_t>(RulesOf(item.kind).basePrice) *
           kQualityPricePercent[static_cast<std::size_t>(item.quality)] / 100;
}

std::string ItemName(const Item& item) {
    const ItemRules& rules = RulesOf(item.kind);
    const bool stacked = rules.stacks && item.count > 1;
    std::string name;
    if (stacked) {
        name += std::to_string(item.count);
        name += ' ';
    }
    name += MaterialName(item.material);
    name += ' ';
    name += rules.name;
    if (stacked) {
        // "12 ceramic plates", "+3 fine glass cups+": a stack names its count.
        name += 's';
    }
    // The quality's marks, Dwarf Fortress's way, ASCII because the UI font
    // has no sun sign. Only junk carries its word inside the marks:
    // "xjunk steel knifex".
    switch (item.quality) {
        case Quality::Junk:
            return "xjunk " + std::move(name) + "x";
        case Quality::Fine:
            return "+" + std::move(name) + "+";
        case Quality::Superior:
            return "*" + std::move(name) + "*";
        case Quality::Exceptional:
            return "=" + std::move(name) + "=";
        case Quality::Masterwork:
            return "@" + std::move(name) + "@";
        case Quality::Plain:
            return name;
    }
    return name;
}

void ItemIndex::Build(const std::vector<Item>& items) {
    items_ = &items;
    byWhere_.clear();
    // The items are sorted by id, so every list below comes out in id order.
    for (const Item& item : items) {
        byWhere_[item.where].push_back(item.id);
    }
}

const std::vector<EntityId>& ItemIndex::In(EntityId where) const {
    const auto found = byWhere_.find(where);
    return found == byWhere_.end() ? none_ : found->second;
}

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

const Item* ItemIndex::Find(EntityId id) const {
    if (items_ == nullptr) {
        return nullptr;
    }
    const auto found = std::lower_bound(
        items_->begin(), items_->end(), id,
        [](const Item& item, EntityId value) { return item.id < value; });
    if (found != items_->end() && found->id == id) {
        return &*found;
    }
    return nullptr;
}

const Item* ItemIndex::First(EntityId where, ItemKind kind) const {
    for (const EntityId id : In(where)) {
        const Item* item = Find(id);
        if (item != nullptr && item->kind == kind) {
            return item;
        }
    }
    return nullptr;
}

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
                // rooms and vacant stores keep no stock.
                case RoomKind::Cinema:
                case RoomKind::Theater:
                case RoomKind::ChargingBay:
                case RoomKind::RepairShop:
                case RoomKind::Arcade:
                case RoomKind::CrewRoom:
                case RoomKind::VacantStore:
                    break;
            }
        }
    }
}

}  // namespace mechapunk::sim