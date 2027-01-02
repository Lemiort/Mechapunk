#pragma once

// Items: the things of the city as saved objects - plates, cups, bottles,
// meals, snacks, coolant, batteries, tools, weapons, bags and parcels (task
// P). An item has a kind, a material, a quality, a condition, an owner and a
// place: a room, a robot's hand, or inside another item such as a shopping
// bag. Venues hold equipment and stock and use it up; workers need their
// job's tool; every item can be inspected.
//
// Durables (a battery, a tool, a weapon, a bag, a parcel) are single items,
// each with its own condition. Consumables (plates, cups, bottles, meals,
// snacks, coolant) are **stacks**: one Item with a `count` of identical
// things (same kind, material, quality, owner and place). A stack's
// `condition` is that of the one in use, and when it reaches 0 that one
// breaks and `count` falls by one at full condition again; this keeps a city
// of 10000 robots at about 30000 items.
//
// No new random draws at run time: generation may draw from a fixed stream,
// and everything later picks by (item id or robot id + tick) % n, as task L
// did, so the city's story stays the same where items change nothing.

#include <array>
#include <cstdint>
#include <map>
#include <string>
#include <string_view>
#include <vector>

#include "mechapunk/sim/GameTime.hpp"
#include "mechapunk/sim/Ids.hpp"

namespace mechapunk::sim {

// What a thing is, in task P's table order.
enum class ItemKind : std::uint8_t {
    Plate,
    Cup,
    Bottle,
    Meal,
    Snack,
    Coolant,
    Battery,
    Wrench,
    Welder,
    Scanner,
    Baton,
    Knife,
    Pipe,
    Pistol,
    Bag,
    Parcel,
    // REQ-278: a robot's own part (of steel) and a piece of clothing (of
    // fabric); both are worn on a robot (ItemPlace::Worn) and never stack.
    BodyPart,
    Garment,
};

// What a thing is made of. A material multiplies the wear a use takes
// (see WearOf): glass 2, ceramic 1.5, plastic 1, steel 0.5, copper 0.7,
// carbon 0.6, synthfood 1.
// REQ-278 adds fabric, what garments are made of (wear 1).
enum class Material : std::uint8_t {
    Plastic,
    Glass,
    Ceramic,
    Steel,
    Copper,
    Carbon,
    Synthfood,
    Fabric,
};

// Quality, Dwarf Fortress's ladder. A quality multiplies the price and the
// wear of an item (see PriceOf and WearOf).
enum class Quality : std::uint8_t {
    Junk,
    Plain,
    Fine,
    Superior,
    Exceptional,
    Masterwork,
};

// Where an item is. `Item::where` is then a room (Room), the robot whose
// hand holds it (Held; that robot's `held` lists it in hand order), or the
// bag or parcel it sits inside (Inside). An item is never in two places.
// REQ-278 adds Worn: a body part or garment sits on the robot it dresses,
// and `where` is that robot.
// REQ-370 adds Kept: a part a robot has bought and carries, in no hand, until
// a clinic fits it; `where` is that robot.
enum class ItemPlace : std::uint8_t { Room, Held, Inside, Worn, Kept };

// One thing, or one stack of identical things, in the city. `condition` is
// per mille and 1000 is full; a stack's is that of the one in use. `charge`
// is a battery's stored charge (0 to `Needs::kMax` from Venues.hpp) or the
// drinks left in an open bottle. `owner` is a robot or an organization;
// `maker` is the workspace that made it and `madeAt` when; empty for what came
// from abroad or was there from the start. Those of a stack are the last
// added thing's (REQ-324). The workspace may be gone.
// REQ-102
struct Item {
    EntityId id;
    ItemKind kind{};
    Material material{};
    Quality quality{Quality::Plain};
    std::uint32_t count{1};
    std::int32_t condition{1000};
    std::int32_t charge{};
    EntityId owner;
    ItemPlace place{};
    EntityId where;
    EntityId maker;
    Tick madeAt{};
    // REQ-278: the design of a body part or garment, its name in the
    // Wardrobe's table; empty for every other kind.
    std::string design;

    bool operator==(const Item&) const = default;
};

// A kind's rules: its name, whether it stacks, the materials it can be made
// of (the first `materialCount` entries of `materials`), its base price, and
// the wear one use takes before the material's and the quality's multipliers
// (0 for a kind that is drunk, eaten or used up instead of worn).
struct ItemRules {
    std::string_view name;
    bool stacks;
    std::array<Material, 3> materials;
    std::uint8_t materialCount;
    std::uint32_t basePrice;
    std::int32_t wearPerUse;
};

// The rules of `kind`.
[[nodiscard]] const ItemRules& RulesOf(ItemKind kind) noexcept;

// The names of the enums, as the save writes them (task P2's glz::meta blocks
// list the same words) and as messages name them.
[[nodiscard]] std::string_view ItemKindName(ItemKind kind) noexcept;
[[nodiscard]] std::string_view MaterialName(Material material) noexcept;
[[nodiscard]] std::string_view QualityName(Quality quality) noexcept;
[[nodiscard]] std::string_view ItemPlaceName(ItemPlace place) noexcept;

// How much one use wears `item`: the kind's wear per use times the material's
// and the quality's wear multipliers (integer percents of 10000), at least 1
// for a kind that wears, and 0 for a kind that does not. Which materials a
// kind may have is validation's rule, not this one's.
[[nodiscard]] std::int32_t WearOf(const Item& item);

// What `item` is worth: its base price times the quality's price multiplier.
[[nodiscard]] std::int64_t PriceOf(const Item& item);

// The name the game shows, Dwarf Fortress's way: "steel knife",
// "xjunk steel knifex", "+glass cup+" (the quality is its marks, not a word,
// except junk's); a stack carries its count: "12 ceramic plates".
[[nodiscard]] std::string ItemName(const Item& item);

// Where the city's items are, a cache rebuilt from them whenever they change
// (like RoomIndex), never saved. The items are sorted by id and every list
// this returns is in id order, so no iteration order decides anything.
class ItemIndex {
public:
    // Indexes `items`, which must outlive the index.
    void Build(const std::vector<Item>& items);

    // The items whose `where` is `where` - in a room, in a robot's hands or
    // inside an item - in id order; empty where nothing lies.
    [[nodiscard]] const std::vector<EntityId>& In(EntityId where) const;

    // The item with this id, or null. Items are sorted by id, so this is a
    // binary search.
    [[nodiscard]] const Item* Find(EntityId id) const;

    // The first item of `kind` at `where`, or null.
    [[nodiscard]] const Item* First(EntityId where, ItemKind kind) const;

private:
    const std::vector<Item>* items_{nullptr};
    std::map<EntityId, std::vector<EntityId>> byWhere_;
    std::vector<EntityId> none_;
};

struct WorldState;

// Fills `WorldState::items` with a city's stock (task P, step P2b): plates
// and cups in every apartment, the equipment and stock of every venue by the
// `items` settings, and one tool of its kind per shift seat of every
// workplace that needs one. Ids come from `state.itemIds`, the city's own
// item counter, so the items are sorted by id; qualities are drawn from
// `Pcg32::FromSeed(seed, kItemStream)`, a fixed stream, so the same seed
// stocks the same city on every machine (guide rule 1). Generation calls it
// (task P, step P2c), so a new city starts stocked.
void StockCity(WorldState& state, std::uint64_t seed);

}  // namespace mechapunk::sim