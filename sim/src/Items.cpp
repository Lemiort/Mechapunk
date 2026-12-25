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
// synthfood 1, fabric 1.
constexpr std::array<std::int32_t, 8> kMaterialWearPercent{
    100,  // Plastic
    200,  // Glass
    150,  // Ceramic
    50,   // Steel
    70,   // Copper
    60,   // Carbon
    100,  // Synthfood
    100,  // Fabric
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
constexpr std::array<ItemRules, 18> kItemRules{{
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
    // REQ-278: a robot's body part and a piece of clothing; neither stacks.
    {"body part",
     false,
     {Material::Steel, Material::Steel, Material::Steel},
     1,
     40,
     4},
    {"garment",
     false,
     {Material::Fabric, Material::Fabric, Material::Fabric},
     1,
     15,
     8},
}};

// The names of the enums, in each enum's order.
constexpr std::array<std::string_view, 8> kMaterialNames{
    "plastic", "glass", "ceramic", "steel", "copper", "carbon", "synthfood",
    "fabric"};
constexpr std::array<std::string_view, 6> kQualityNames{
    "junk", "plain", "fine", "superior", "exceptional", "masterwork"};
constexpr std::array<std::string_view, 4> kItemPlaceNames{
    "room", "held", "inside", "worn"};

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

// REQ-103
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

}  // namespace mechapunk::sim