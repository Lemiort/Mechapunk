#pragma once

// The wardrobe: the tables of body part and garment designs, the suits and
// outfits a robot can wear, and the look a robot is drawn with (task T019,
// REQ-278). The tables are fixed here because the headless runner has no
// assets (research.md R11); a look is drawn from a generator of its own per
// robot, so no existing draw moves and a robot's look does not depend on who
// arrived before it (R12). Suits with a hat or hood that hides the hair come
// without hair, as the finished characters do (R13).
//
// The tables are not saved: they are the game's shape, and a robot's saved
// items (REQ-279) name a design from them. The view looks a robot's items up in
// the outfit table to draw it (R13).

#include <cstdint>
#include <expected>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "mechapunk/sim/Items.hpp"

namespace mechapunk::sim {

// Where a design sits on a robot. The head slots carry no style; the body
// slots carry one design per style, so a style picks exactly one design in
// each. Hair is optional: a suit that hides it leaves the slot empty.
// REQ-278
enum class WardrobeSlot : std::uint8_t {
    Face,
    Jaw,
    Ears,
    Torso,
    Arms,
    LeftHand,
    RightHand,
    Legs,
    Hair,
};

// The four body styles of the export. A suit is made for one or more of them;
// an outfit is a style and a suit that fit together.
// REQ-278
enum class WardrobeStyle : std::uint8_t {
    Standard,
    Heavy,
    Light,
    Feminine,
};

// One body part or garment design. `slot` is the body slot a part fills; a
// garment fills no body slot (the export's fit slots - head, outer, waist -
// are what the view attaches by, research.md R13), so it is empty. `style` is
// the style of a body slot's design; the head slots and garments have none.
// `basePrice` is what one of them is worth at plain quality.
// REQ-278
struct Design {
    std::string_view name;
    ItemKind kind;
    std::optional<WardrobeSlot> slot;
    std::optional<WardrobeStyle> style;
    std::uint32_t basePrice;
};

// A suit: a name, the garments it wears, whether it allows hair (a hat or hood
// that hides the hair comes without hair, R13), and whether new robots get it
// (the clear raincoat's and the courier uniform are not given to them, R10).
// REQ-278
struct Suit {
    std::string_view name;
    std::vector<std::string_view> garments;
    bool hairAllowed;
    bool forNewRobots;
};

// A style and a suit that fit together: the outfit a robot wears. `suit` points
// into the `Suits()` table, so two outfits naming the same suit share a
// pointer.
// REQ-278
struct Outfit {
    WardrobeStyle style;
    const Suit* suit;
};

// The look a robot is drawn with: its outfit and the head designs it wears.
// `outfit` points into the `OutfitsForNewRobots()` table. `hair` is empty when
// the robot has no hair (a suit that hides it, or the draw said none), and
// `hasHair` says the same.
// REQ-278
struct Look {
    const Outfit* outfit;
    std::string_view face;
    std::string_view jaw;
    std::string_view ears;
    std::string_view hair;
    bool hasHair;
};

// The 79 designs: 34 body parts and the export's 45 garments. Filled from the
// export's parts.json (task T019); the table is the source of truth, so a
// design's name, slot and style are read from here and nowhere else.
// REQ-278
[[nodiscard]] const std::vector<Design>& Designs() noexcept;

// The 20 suits, in the export's alphabetical order.
// REQ-278
[[nodiscard]] const std::vector<Suit>& Suits() noexcept;

// The 68 outfits a style and a suit make: suit-major, style-minor.
// REQ-278
[[nodiscard]] const std::vector<Outfit>& Outfits() noexcept;

// The 60 outfits new robots get: every outfit but the clear raincoat's four
// (research.md R10) and the courier uniform's four.
// REQ-278
[[nodiscard]] const std::vector<Outfit>& OutfitsForNewRobots() noexcept;

// What a courier is seen in on its shift, whatever clothes it owns. No robot
// has it as an item.
// REQ-328
[[nodiscard]] const Suit& CourierUniform() noexcept;

// The body parts among `designs`, in the courier uniform. The names of the
// uniform's garments outlive the call; the others are the caller's.
// REQ-328
[[nodiscard]] std::vector<std::string_view> InCourierUniform(std::span<const std::string_view> designs);

// The outfit a set of designs names: a robot's body parts and garments
// together. The styles of its body parts must agree, some suit must wear every
// garment in the set, and the suit with the most such garments wins (a tie is
// no outfit); the winning suit must be made for the style. Empty when the set
// is no outfit.
// REQ-278
[[nodiscard]] std::optional<Outfit> FindOutfit(
    std::span<const std::string_view> designs);

// The look robot `robotId` of a city with `seed` is drawn with, from a
// generator of its own, `Pcg32::FromSeed(seed, kOutfitStream + robotId)`
// (research.md R12). The same seed and id always give the same look, and the
// look is always a valid outfit for new robots with head designs of their
// slots.
// REQ-278
[[nodiscard]] Look ChooseLook(std::uint64_t seed, std::uint64_t robotId);

// What a robot of a city with `seed` wears when it is new, by `ChooseLook`.
struct WornDesign {
    ItemKind kind{};
    std::string_view design;
};
[[nodiscard]] std::vector<WornDesign> LookItems(std::uint64_t seed, EntityId robot);

// Gives robot `robot` its items: the body parts and garments of the look
// `ChooseLook` draws for it, worn, plain, whole and its own (data-model.md
// "Life of an item on a robot"). The robot must not be dressed already.
// REQ-279
void DressRobot(WorldState& state, EntityId robot);

// Dresses every robot that wears nothing: all of a new city's, and those a
// test built by hand.
// REQ-279
void DressUndressed(WorldState& state);

// The rules on items a loaded or running world keeps (data-model.md "Rules
// checked on load"); the robots must be sorted by id.
// REQ-279
[[nodiscard]] std::expected<void, std::string> ValidateItems(
    const WorldState& state);

}  // namespace mechapunk::sim