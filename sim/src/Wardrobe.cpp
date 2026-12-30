// REQ-278: the wardrobe's tables and the look a robot is drawn with.
//
// The tables are hardcoded here because the headless runner has no assets
// (research.md R11): the export's 45 garment labels, the 20 suits and their
// garments, and the body part designs are the game's shape, read from the
// export once and fixed here. A look is drawn from a generator of its own per
// robot (research.md R12), so no existing draw moves and a robot's look does
// not depend on who arrived before it. Nothing here is saved.

#include "mechapunk/sim/Wardrobe.hpp"

#include <algorithm>
#include <optional>
#include <span>
#include <set>
#include <string_view>
#include <vector>

#include "mechapunk/sim/Random.hpp"

namespace mechapunk::sim {
namespace {

// The generator stream looks are drawn from (research.md R12). Streams 1-8 and
// 11 (items) are in use; 12 is free, so no existing draw moves.
constexpr std::uint64_t kOutfitStream = 12;

// What one body part or garment is worth at plain quality (data-model.md).
constexpr std::uint32_t kBodyPartPrice = 40;
constexpr std::uint32_t kGarmentPrice = 15;

// The "Courier" suit is an everyday one of the export's.
constexpr std::string_view kCourierUniform = "CourierUniform";

// The design whose name is `name`, or nullptr when no design carries it.
const Design* FindDesign(std::string_view name) {
    for (const Design& design : Designs()) {
        if (design.name == name) {
            return &design;
        }
    }
    return nullptr;
}

// The head designs a look is drawn from, in table order. Built once from
// Designs(), so the look and the table cannot drift apart.
struct HeadDesigns {
    std::vector<std::string_view> faces;
    std::vector<std::string_view> jaws;
    std::vector<std::string_view> ears;
    std::vector<std::string_view> hairs;
};

const HeadDesigns& HeadDesignNames() {
    static const HeadDesigns head = [] {
        HeadDesigns result;
        for (const Design& design : Designs()) {
            if (!design.slot.has_value()) {
                continue;
            }
            if (*design.slot == WardrobeSlot::Face) {
                result.faces.push_back(design.name);
            } else if (*design.slot == WardrobeSlot::Jaw) {
                result.jaws.push_back(design.name);
            } else if (*design.slot == WardrobeSlot::Ears) {
                result.ears.push_back(design.name);
            } else if (*design.slot == WardrobeSlot::Hair) {
                result.hairs.push_back(design.name);
            }
        }
        return result;
    }();
    return head;
}

// The styles a suit is made for. Sixteen suits are made for all four; four are
// made for one (data-model.md). Style-minor order is the enum's.
std::vector<WardrobeStyle> StylesOf(std::string_view name) {
    if (name == "Detective") {
        return {WardrobeStyle::Standard};
    }
    if (name == "Diva") {
        return {WardrobeStyle::Feminine};
    }
    if (name == "Qipao") {
        return {WardrobeStyle::Light};
    }
    if (name == "QipaoBomber") {
        return {WardrobeStyle::Feminine};
    }
    return {WardrobeStyle::Standard, WardrobeStyle::Heavy,
            WardrobeStyle::Light, WardrobeStyle::Feminine};
}

}  // namespace

// The 79 designs: 34 body parts and the export's 45 garments. Body parts fill
// a body slot; the head slots carry no style and the body slots one design per
// style. Garments fill no body slot (the export's fit slots - head, outer,
// waist - are what the view attaches by, research.md R13), so their slot is
// empty, and they carry no style either.
const std::vector<Design>& Designs() noexcept {
    static const std::vector<Design> designs = {
        // The head: four faces, four jaws, two pairs of ears, four hairs.
        {"Body_Face0", ItemKind::BodyPart, WardrobeSlot::Face, std::nullopt,
         kBodyPartPrice},
        {"Body_Face1", ItemKind::BodyPart, WardrobeSlot::Face, std::nullopt,
         kBodyPartPrice},
        {"Body_Face2", ItemKind::BodyPart, WardrobeSlot::Face, std::nullopt,
         kBodyPartPrice},
        {"Body_Face3", ItemKind::BodyPart, WardrobeSlot::Face, std::nullopt,
         kBodyPartPrice},
        {"Body_Jaw0", ItemKind::BodyPart, WardrobeSlot::Jaw, std::nullopt,
         kBodyPartPrice},
        {"Body_Jaw1", ItemKind::BodyPart, WardrobeSlot::Jaw, std::nullopt,
         kBodyPartPrice},
        {"Body_Jaw2", ItemKind::BodyPart, WardrobeSlot::Jaw, std::nullopt,
         kBodyPartPrice},
        {"Body_Jaw3", ItemKind::BodyPart, WardrobeSlot::Jaw, std::nullopt,
         kBodyPartPrice},
        {"Body_Ears0", ItemKind::BodyPart, WardrobeSlot::Ears, std::nullopt,
         kBodyPartPrice},
        {"Body_Ears1", ItemKind::BodyPart, WardrobeSlot::Ears, std::nullopt,
         kBodyPartPrice},
        {"Body_Hair1", ItemKind::BodyPart, WardrobeSlot::Hair, std::nullopt,
         kBodyPartPrice},
        {"Body_Hair2", ItemKind::BodyPart, WardrobeSlot::Hair, std::nullopt,
         kBodyPartPrice},
        {"Body_Hair3", ItemKind::BodyPart, WardrobeSlot::Hair, std::nullopt,
         kBodyPartPrice},
        {"Body_Hair4", ItemKind::BodyPart, WardrobeSlot::Hair, std::nullopt,
         kBodyPartPrice},
        // The body slots, one design per style each.
        {"Body_Torso_Standard", ItemKind::BodyPart, WardrobeSlot::Torso,
         WardrobeStyle::Standard, kBodyPartPrice},
        {"Body_Torso_Heavy", ItemKind::BodyPart, WardrobeSlot::Torso,
         WardrobeStyle::Heavy, kBodyPartPrice},
        {"Body_Torso_Light", ItemKind::BodyPart, WardrobeSlot::Torso,
         WardrobeStyle::Light, kBodyPartPrice},
        {"Body_Torso_Feminine", ItemKind::BodyPart, WardrobeSlot::Torso,
         WardrobeStyle::Feminine, kBodyPartPrice},
        {"Body_Arms_Standard", ItemKind::BodyPart, WardrobeSlot::Arms,
         WardrobeStyle::Standard, kBodyPartPrice},
        {"Body_Arms_Heavy", ItemKind::BodyPart, WardrobeSlot::Arms,
         WardrobeStyle::Heavy, kBodyPartPrice},
        {"Body_Arms_Light", ItemKind::BodyPart, WardrobeSlot::Arms,
         WardrobeStyle::Light, kBodyPartPrice},
        {"Body_Arms_Feminine", ItemKind::BodyPart, WardrobeSlot::Arms,
         WardrobeStyle::Feminine, kBodyPartPrice},
        {"Body_LeftHand_Standard", ItemKind::BodyPart, WardrobeSlot::LeftHand,
         WardrobeStyle::Standard, kBodyPartPrice},
        {"Body_LeftHand_Heavy", ItemKind::BodyPart, WardrobeSlot::LeftHand,
         WardrobeStyle::Heavy, kBodyPartPrice},
        {"Body_LeftHand_Light", ItemKind::BodyPart, WardrobeSlot::LeftHand,
         WardrobeStyle::Light, kBodyPartPrice},
        {"Body_LeftHand_Feminine", ItemKind::BodyPart, WardrobeSlot::LeftHand,
         WardrobeStyle::Feminine, kBodyPartPrice},
        {"Body_RightHand_Standard", ItemKind::BodyPart,
         WardrobeSlot::RightHand, WardrobeStyle::Standard, kBodyPartPrice},
        {"Body_RightHand_Heavy", ItemKind::BodyPart, WardrobeSlot::RightHand,
         WardrobeStyle::Heavy, kBodyPartPrice},
        {"Body_RightHand_Light", ItemKind::BodyPart, WardrobeSlot::RightHand,
         WardrobeStyle::Light, kBodyPartPrice},
        {"Body_RightHand_Feminine", ItemKind::BodyPart,
         WardrobeSlot::RightHand, WardrobeStyle::Feminine, kBodyPartPrice},
        {"Body_Legs_Standard", ItemKind::BodyPart, WardrobeSlot::Legs,
         WardrobeStyle::Standard, kBodyPartPrice},
        {"Body_Legs_Heavy", ItemKind::BodyPart, WardrobeSlot::Legs,
         WardrobeStyle::Heavy, kBodyPartPrice},
        {"Body_Legs_Light", ItemKind::BodyPart, WardrobeSlot::Legs,
         WardrobeStyle::Light, kBodyPartPrice},
        {"Body_Legs_Feminine", ItemKind::BodyPart, WardrobeSlot::Legs,
         WardrobeStyle::Feminine, kBodyPartPrice},
        // The export's 45 garments, in its alphabetical order. Evening gown and
        // the Monk's are here though no suit wears them; the fishnets too.
        {"Cat-ear headset", ItemKind::Garment, std::nullopt, std::nullopt,
         kGarmentPrice},
        {"Chest harness", ItemKind::Garment, std::nullopt, std::nullopt,
         kGarmentPrice},
        {"Clear raincoat", ItemKind::Garment, std::nullopt, std::nullopt,
         kGarmentPrice},
        {"Corset", ItemKind::Garment, std::nullopt, std::nullopt,
         kGarmentPrice},
        {"Courier backpack", ItemKind::Garment, std::nullopt, std::nullopt,
         kGarmentPrice},
        {"Courier jacket", ItemKind::Garment, std::nullopt, std::nullopt,
         kGarmentPrice},
        {"Detective belt", ItemKind::Garment, std::nullopt, std::nullopt,
         kGarmentPrice},
        {"Detective fedora", ItemKind::Garment, std::nullopt, std::nullopt,
         kGarmentPrice},
        {"Detective shirt", ItemKind::Garment, std::nullopt, std::nullopt,
         kGarmentPrice},
        {"Detective shoes", ItemKind::Garment, std::nullopt, std::nullopt,
         kGarmentPrice},
        {"Detective tie", ItemKind::Garment, std::nullopt, std::nullopt,
         kGarmentPrice},
        {"Detective trench coat", ItemKind::Garment, std::nullopt, std::nullopt,
         kGarmentPrice},
        {"Detective trousers", ItemKind::Garment, std::nullopt, std::nullopt,
         kGarmentPrice},
        {"Detective waistcoat", ItemKind::Garment, std::nullopt, std::nullopt,
         kGarmentPrice},
        {"Diva bodice", ItemKind::Garment, std::nullopt, std::nullopt,
         kGarmentPrice},
        {"Diva brooch", ItemKind::Garment, std::nullopt, std::nullopt,
         kGarmentPrice},
        {"Diva feather pin", ItemKind::Garment, std::nullopt, std::nullopt,
         kGarmentPrice},
        {"Diva heels", ItemKind::Garment, std::nullopt, std::nullopt,
         kGarmentPrice},
        {"Diva petal overskirt", ItemKind::Garment, std::nullopt, std::nullopt,
         kGarmentPrice},
        {"Diva pleated skirt", ItemKind::Garment, std::nullopt, std::nullopt,
         kGarmentPrice},
        {"Evening gown", ItemKind::Garment, std::nullopt, std::nullopt,
         kGarmentPrice},
        {"Fishnet stockings", ItemKind::Garment, std::nullopt, std::nullopt,
         kGarmentPrice},
        {"Glow choker", ItemKind::Garment, std::nullopt, std::nullopt,
         kGarmentPrice},
        {"Halter crop top", ItemKind::Garment, std::nullopt, std::nullopt,
         kGarmentPrice},
        {"LED mask", ItemKind::Garment, std::nullopt, std::nullopt,
         kGarmentPrice},
        {"Monk cowl", ItemKind::Garment, std::nullopt, std::nullopt,
         kGarmentPrice},
        {"Monk rope belt", ItemKind::Garment, std::nullopt, std::nullopt,
         kGarmentPrice},
        {"Monk skirt", ItemKind::Garment, std::nullopt, std::nullopt,
         kGarmentPrice},
        {"Monk wrap", ItemKind::Garment, std::nullopt, std::nullopt,
         kGarmentPrice},
        {"Neon bomber jacket", ItemKind::Garment, std::nullopt, std::nullopt,
         kGarmentPrice},
        {"Neon kasa hat", ItemKind::Garment, std::nullopt, std::nullopt,
         kGarmentPrice},
        {"Neon qipao", ItemKind::Garment, std::nullopt, std::nullopt,
         kGarmentPrice},
        {"Neon visor", ItemKind::Garment, std::nullopt, std::nullopt,
         kGarmentPrice},
        {"Netrunner bodysuit", ItemKind::Garment, std::nullopt, std::nullopt,
         kGarmentPrice},
        {"Opera gloves", ItemKind::Garment, std::nullopt, std::nullopt,
         kGarmentPrice},
        {"Platform boots", ItemKind::Garment, std::nullopt, std::nullopt,
         kGarmentPrice},
        {"Pleated mini skirt", ItemKind::Garment, std::nullopt, std::nullopt,
         kGarmentPrice},
        {"Street beanie", ItemKind::Garment, std::nullopt, std::nullopt,
         kGarmentPrice},
        {"Street hoodie", ItemKind::Garment, std::nullopt, std::nullopt,
         kGarmentPrice},
        {"Street joggers", ItemKind::Garment, std::nullopt, std::nullopt,
         kGarmentPrice},
        {"Street sneakers", ItemKind::Garment, std::nullopt, std::nullopt,
         kGarmentPrice},
        {"Techwear trousers", ItemKind::Garment, std::nullopt, std::nullopt,
         kGarmentPrice},
        {"Thigh holster", ItemKind::Garment, std::nullopt, std::nullopt,
         kGarmentPrice},
        {"Thigh-high stockings", ItemKind::Garment, std::nullopt, std::nullopt,
         kGarmentPrice},
        {"Utility belt", ItemKind::Garment, std::nullopt, std::nullopt,
         kGarmentPrice},
    };
    return designs;
}

// The 20 suits, in the export's alphabetical order. A suit that hides the hair
// under a hat or hood (Street and ShirtJoggers' beanie, RainRunner's kasa hat,
// Detective's fedora) comes without hair; the cat-ear headset and the Diva's
// feather pin sit on the head but do not hide it, so those suits keep their
// hair (research.md R13). The clear raincoat's suit is not given to new
// robots (research.md R10), nor is the courier uniform (REQ-328). One table, so an outfit's `suit` pointer is the
// same in every table that names it.
const std::vector<Suit>& Suits() noexcept {
    static const std::vector<Suit> suits = {
        {"Arcade",
         {"Halter crop top", "Pleated mini skirt", "Thigh-high stockings",
          "Platform boots", "Glow choker", "Cat-ear headset", "Opera gloves"},
         true, true},
        {"Bartender",
         {"Detective shirt", "Detective waistcoat", "Detective trousers",
          "Detective belt", "Street sneakers"},
         true, true},
        {"BomberJoggers",
         {"Halter crop top", "Neon bomber jacket", "Street joggers",
          "Platform boots", "Neon visor"},
         true, true},
        {"BomberTechwear",
         {"Halter crop top", "Neon bomber jacket", "Techwear trousers",
          "Street sneakers"},
         true, true},
        {"BomberTie",
         {"Detective shirt", "Detective tie", "Corset", "Techwear trousers",
          "Platform boots", "Neon bomber jacket"},
         true, true},
        {"CorsetPunk",
         {"Detective shirt", "Corset", "Pleated mini skirt", "Platform boots",
          "Thigh holster", "Glow choker", "Thigh-high stockings"},
         true, true},
        {"Courier",
         {"Netrunner bodysuit", "Techwear trousers", "Utility belt",
          "Chest harness", "Street sneakers"},
         true, true},
        // Worn on shift, not owned. REQ-328
        {kCourierUniform,
         {"Courier jacket", "Courier backpack", "Street joggers",
          "Street sneakers"},
         true, false},
        {"Detective",
         {"Detective shirt", "Detective tie", "Detective waistcoat",
          "Detective trousers", "Detective belt", "Detective shoes",
          "Detective trench coat", "Detective fedora"},
         false, true},
        {"Diva",
         {"Diva bodice", "Diva petal overskirt", "Diva pleated skirt",
          "Diva brooch", "Diva heels", "Diva feather pin"},
         true, true},
        {"Gym",
         {"Halter crop top", "Street joggers", "Street sneakers"},
         true, true},
        {"HoodieSkirt",
         {"Street hoodie", "Pleated mini skirt", "Thigh-high stockings",
          "Street sneakers"},
         true, true},
        {"Netrunner",
         {"Netrunner bodysuit", "Neon bomber jacket", "Utility belt",
          "Platform boots", "Neon visor"},
         true, true},
        {"Office",
         {"Detective shirt", "Detective trousers", "Detective belt",
          "Detective shoes"},
         true, true},
        {"Qipao",
         {"Neon qipao", "Opera gloves", "Thigh-high stockings",
          "Platform boots"},
         true, true},
        {"QipaoBomber",
         {"Neon qipao", "Neon bomber jacket", "Street sneakers"},
         true, true},
        {"RainRunner",
         {"Halter crop top", "Techwear trousers", "Clear raincoat",
          "Chest harness", "Platform boots", "LED mask", "Neon kasa hat"},
         false, false},
        {"ShirtJoggers",
         {"Detective shirt", "Street joggers", "Street sneakers",
          "Street beanie"},
         false, true},
        {"Street",
         {"Street hoodie", "Street joggers", "Street sneakers",
          "Street beanie"},
         false, true},
        {"Techwear",
         {"Street hoodie", "Techwear trousers", "Platform boots", "LED mask"},
         true, true},
    };
    return suits;
}

// The 68 outfits a style and a suit make: suit-major over the 20 suits in
// alphabetical order, style-minor in the enum's order.
const std::vector<Outfit>& Outfits() noexcept {
    static const std::vector<Outfit> outfits = [] {
        const std::vector<Suit>& suits = Suits();
        std::vector<Outfit> result;
        for (const Suit& suit : suits) {
            for (WardrobeStyle style : StylesOf(suit.name)) {
                result.push_back(Outfit{style, &suit});
            }
        }
        return result;
    }();
    return outfits;
}

// The 60 outfits new robots get: every outfit but the clear raincoat's four
// (research.md R10) and the courier uniform's four. The suit pointers are the `Suits()` table's, so an outfit
// here and the same outfit in `Outfits()` share a suit pointer.
const std::vector<Outfit>& OutfitsForNewRobots() noexcept {
    static const std::vector<Outfit> outfits = [] {
        std::vector<Outfit> result;
        for (const Outfit& outfit : Outfits()) {
            if (outfit.suit->forNewRobots) {
                result.push_back(outfit);
            }
        }
        return result;
    }();
    return outfits;
}

const Suit& CourierUniform() noexcept {
    static const Suit& uniform = *std::ranges::find(Suits(), kCourierUniform, &Suit::name);
    return uniform;
}

std::vector<std::string_view> InCourierUniform(std::span<const std::string_view> designs) {
    std::vector<std::string_view> worn;
    for (const std::string_view name : designs) {
        const Design* design = FindDesign(name);
        if (design != nullptr && design->kind == ItemKind::BodyPart) {
            worn.push_back(name);
        }
    }
    worn.insert(worn.end(), CourierUniform().garments.begin(), CourierUniform().garments.end());
    return worn;
}

// The outfit a set of designs names. The styles of its body parts must agree;
// some suit must wear every garment in the set, and the suit with the most
// such garments wins (a tie is no outfit); the winning suit must be made for
// the style.
std::optional<Outfit> FindOutfit(
    std::span<const std::string_view> designs) {
    // The style of the body parts: garments and the head slots carry none, so
    // they are skipped; two styles that disagree are no outfit.
    std::optional<WardrobeStyle> style;
    for (std::string_view name : designs) {
        const Design* design = FindDesign(name);
        if (design == nullptr || !design->style.has_value()) {
            continue;
        }
        if (!style.has_value()) {
            style = design->style;
        } else if (*style != *design->style) {
            return std::nullopt;
        }
    }
    if (!style.has_value()) {
        return std::nullopt;
    }

    // The suit that wears the most of the set, with all its garments in the
    // set; a tie at the most is no outfit.
    const std::set<std::string_view> inSet(designs.begin(), designs.end());
    const Suit* best = nullptr;
    std::size_t worn = 0;
    bool tie = false;
    for (const Suit& suit : Suits()) {
        std::size_t count = 0;
        bool allIn = true;
        for (std::string_view garment : suit.garments) {
            if (inSet.contains(garment)) {
                ++count;
            } else {
                allIn = false;
                break;
            }
        }
        if (!allIn) {
            continue;
        }
        if (best == nullptr || count > worn) {
            best = &suit;
            worn = count;
            tie = false;
        } else if (count == worn) {
            tie = true;
        }
    }
    if (best == nullptr || tie) {
        return std::nullopt;
    }

    // The winning suit must be made for the style.
    for (const Outfit& outfit : Outfits()) {
        if (outfit.suit == best && outfit.style == *style) {
            return outfit;
        }
    }
    return std::nullopt;
}

// The look robot `robotId` of a city with `seed` is drawn with, from a
// generator of its own, `Pcg32::FromSeed(seed, kOutfitStream + robotId)`
// (research.md R12). The draw order is fixed - the outfit first, then the head
// - so the same seed and id always give the same look on every platform and
// every run, and the look is always a valid outfit for new robots.
Look ChooseLook(std::uint64_t seed, std::uint64_t robotId) {
    Pcg32 rand = Pcg32::FromSeed(seed, kOutfitStream + robotId);

    const std::vector<Outfit>& outfits = OutfitsForNewRobots();
    const Outfit& outfit =
        outfits[rand.UniformInt(0, static_cast<std::uint32_t>(outfits.size()) - 1)];

    const HeadDesigns& head = HeadDesignNames();
    Look look;
    look.outfit = &outfit;
    look.face =
        head.faces[rand.UniformInt(0, static_cast<std::uint32_t>(head.faces.size()) - 1)];
    look.jaw =
        head.jaws[rand.UniformInt(0, static_cast<std::uint32_t>(head.jaws.size()) - 1)];
    look.ears =
        head.ears[rand.UniformInt(0, static_cast<std::uint32_t>(head.ears.size()) - 1)];
    // Half the robots want hair; a suit that hides it leaves the slot empty
    // (research.md R13), and the hair design is drawn only when it is worn.
    const bool wantsHair = rand.UniformInt(0, 1) == 0;
    look.hasHair = wantsHair && outfit.suit->hairAllowed;
    if (look.hasHair) {
        look.hair = head.hairs[
            rand.UniformInt(0, static_cast<std::uint32_t>(head.hairs.size()) - 1)];
    } else {
        look.hair = std::string_view{};
    }
    return look;
}

}  // namespace mechapunk::sim