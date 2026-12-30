// REQ-281: a robot's items give the parts and fits it is drawn with.
#include <gtest/gtest.h>

#include <algorithm>
#include <cstddef>
#include <filesystem>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "RobotLook.hpp"
#include "mechapunk/sim/Wardrobe.hpp"

namespace mechapunk {
namespace {

using Pieces = std::set<std::pair<std::string, std::string>>;

const RobotCatalogue& Catalogue() {
    static const RobotCatalogue catalogue = *ReadRobotCatalogue(
        std::filesystem::path{MECHAPUNK_ROBOT_DIR} / "catalogue.json");
    return catalogue;
}

RobotLookBook Book(std::string_view missing = {}) {
    std::vector<bool> loaded;
    for (const RobotCataloguePart& part : Catalogue().parts) {
        loaded.push_back(part.name != missing);
    }
    return {Catalogue(), std::move(loaded)};
}

Pieces Named(const std::vector<RobotPiece>& look) {
    Pieces named;
    for (const RobotPiece& piece : look) {
        const RobotCataloguePart& part = Catalogue().parts.at(piece.part);
        named.emplace(part.name, part.fits.at(piece.fit));
    }
    return named;
}

// The designs of the character a catalogue outfit was taken from.
std::vector<std::string_view> DesignsOf(const RobotCatalogueOutfit& outfit) {
    const auto wears = [&](std::string_view part) {
        return std::ranges::contains(outfit.parts, part,
                                     &RobotCataloguePiece::part);
    };
    std::vector<std::string_view> designs;
    for (const sim::Design& design : sim::Designs()) {
        using enum sim::WardrobeSlot;
        if (design.kind == sim::ItemKind::Garment) {
            continue;
        }
        if (design.slot == Ears) {
            if ((design.name == "Body_Ears1") == wears("Body_Ears1")) {
                designs.push_back(design.name);
            }
        } else if (design.slot == Face || design.slot == Jaw ||
                   design.slot == Hair) {
            if (wears(design.name)) {
                designs.push_back(design.name);
            }
        } else if (std::string_view{design.name}.ends_with(outfit.style)) {
            designs.push_back(design.name);
        }
    }
    for (const sim::Suit& suit : sim::Suits()) {
        if (suit.name == outfit.suit) {
            designs.insert(designs.end(), suit.garments.begin(),
                           suit.garments.end());
        }
    }
    return designs;
}

const RobotCatalogueOutfit& Outfit(std::string_view style,
                                   std::string_view suit) {
    return *std::ranges::find_if(*Catalogue().outfits, [&](const auto& outfit) {
        return outfit.style == style && outfit.suit == suit;
    });
}

TEST(RobotLook, EachOutfitGivesTheCataloguesPartsAndFits) {
    const RobotLookBook book = Book();
    ASSERT_TRUE(Catalogue().outfits.has_value());
    for (const RobotCatalogueOutfit& outfit : *Catalogue().outfits) {
        Pieces wanted;
        for (const RobotCataloguePiece& piece : outfit.parts) {
            wanted.emplace(piece.part, piece.fit);
        }
        const std::vector<RobotPiece> look = book.LookOf(DesignsOf(outfit));
        EXPECT_EQ(Named(look), wanted) << outfit.style << ' ' << outfit.suit;
        EXPECT_EQ(look.size(), wanted.size()) << outfit.suit;
    }
}

TEST(RobotLook, OtherClothesAndAnotherHeadGiveAnotherLook) {
    const RobotLookBook book = Book();
    const auto street = DesignsOf(Outfit("Standard", "Street"));
    const auto gym = DesignsOf(Outfit("Standard", "Gym"));
    EXPECT_NE(Named(book.LookOf(street)), Named(book.LookOf(gym)));

    auto other = street;
    std::ranges::replace(other, std::string_view{"Body_Face0"},
                         std::string_view{"Body_Face1"});
    const Pieces look = Named(book.LookOf(other));
    EXPECT_TRUE(look.contains({"Body_Face1", "Any"}));
    EXPECT_FALSE(look.contains({"Body_Face0", "Any"}));
}

TEST(RobotLook, AMissingPartGivesAnotherOfItsSortOrNoGarment) {
    const auto designs = DesignsOf(Outfit("Standard", "Street"));
    const std::size_t all = Book().LookOf(designs).size();

    const auto face = Book("Body_Face0").LookOf(designs);
    EXPECT_EQ(face.size(), all);
    EXPECT_TRUE(std::ranges::any_of(Named(face), [](const auto& piece) {
        return piece.first.starts_with("Body_Face") &&
               piece.first != "Body_Face0";
    }));

    const auto hoodie = Book("StreetHoodie").LookOf(designs);
    EXPECT_EQ(hoodie.size(), all - 1);

    EXPECT_TRUE(Book().LookOf({}).empty());
}

// REQ-293: a robot put together part by part.
RobotChoice ChoiceFrom(const std::vector<std::string_view>& designs) {
    RobotChoice choice;
    for (const std::string_view name : designs) {
        const auto design = std::ranges::find(sim::Designs(), name, &sim::Design::name);
        if (design->slot) {
            choice.slots.at(static_cast<std::size_t>(*design->slot)) = design->name;
        } else {
            choice.garments.push_back(design->name);
        }
    }
    return choice;
}

// Whether any part of the design is among the pieces.
bool Draws(const Pieces& pieces, std::string_view design) {
    const auto& parts = Catalogue().designs->at(std::string{design});
    return std::ranges::any_of(pieces, [&](const auto& piece) { return std::ranges::contains(parts, piece.first); });
}

RobotChoice Street(sim::WardrobeStyle style) {
    const auto suit = std::ranges::find(sim::Suits(), "Street", &sim::Suit::name);
    return ChoiceOf(style, *suit, "Body_Face0", "Body_Jaw0", "Body_Ears0", "Body_Hair1");
}

constexpr std::array kAllStyles{sim::WardrobeStyle::Standard, sim::WardrobeStyle::Heavy, sim::WardrobeStyle::Light,
                                sim::WardrobeStyle::Feminine};

TEST(RobotLook, AFreeChoiceThatIsAnOutfitGivesTheOutfitsPieces) {
    const RobotLookBook book = Book();
    for (const RobotCatalogueOutfit& outfit : *Catalogue().outfits) {
        const auto designs = DesignsOf(outfit);
        EXPECT_EQ(Named(book.PiecesOf(ChoiceFrom(designs))), Named(book.LookOf(designs)))
            << outfit.style << ' ' << outfit.suit;
    }
}

// Free mixes go their own way through the catalogue: a robot that lost a hand
// keeps every other piece as its outfit has it, in the same fit.
TEST(RobotLook, AnOutfitWithoutAHandKeepsItsOtherPiecesAndFits) {
    const RobotLookBook book = Book();
    for (const RobotCatalogueOutfit& outfit : *Catalogue().outfits) {
        const auto designs = DesignsOf(outfit);
        RobotChoice choice = ChoiceFrom(designs);
        constexpr auto kHand = static_cast<std::size_t>(sim::WardrobeSlot::LeftHand);
        const auto& hand = Catalogue().designs->at(std::string{choice.slots[kHand]});
        choice.slots[kHand] = {};
        Pieces wanted = Named(book.LookOf(designs));
        std::erase_if(wanted, [&](const auto& piece) { return std::ranges::contains(hand, piece.first); });
        EXPECT_EQ(Named(book.PiecesOf(choice)), wanted) << outfit.style << ' ' << outfit.suit;
    }
}

TEST(RobotLook, EveryBodyPartOfAMixOfStylesIsDrawn) {
    const RobotLookBook book = Book();
    for (const sim::WardrobeStyle base : kAllStyles) {
        for (const sim::WardrobeStyle other : kAllStyles) {
            for (std::size_t slot = 0; slot < kRobotSlots; ++slot) {
                RobotChoice choice = Street(base);
                choice.garments.clear();
                choice.slots[slot] = Street(other).slots[slot];
                const Pieces pieces = Named(book.PiecesOf(choice));
                for (const std::string_view design : choice.slots) {
                    EXPECT_TRUE(Draws(pieces, design)) << design;
                }
            }
        }
    }
}

TEST(RobotLook, EveryGarmentIsDrawnAloneOnEveryStyle) {
    const RobotLookBook book = Book();
    for (const sim::Design& design : sim::Designs()) {
        if (design.kind != sim::ItemKind::Garment) {
            continue;
        }
        for (const sim::WardrobeStyle style : kAllStyles) {
            RobotChoice choice = Street(style);
            choice.garments = {design.name};
            EXPECT_TRUE(Draws(Named(book.PiecesOf(choice)), design.name)) << design.name;
        }
    }
}

TEST(RobotLook, NoneDrawsNothingOfItsSlot) {
    const RobotLookBook book = Book();
    RobotChoice choice = Street(sim::WardrobeStyle::Standard);
    choice.garments.clear();
    constexpr auto kHand = static_cast<std::size_t>(sim::WardrobeSlot::LeftHand);
    const std::string_view hand = choice.slots[kHand];
    ASSERT_TRUE(Draws(Named(book.PiecesOf(choice)), hand));
    choice.slots[kHand] = {};
    EXPECT_FALSE(Draws(Named(book.PiecesOf(choice)), hand));

    choice.slots = {};
    EXPECT_TRUE(book.PiecesOf(choice).empty());
}

TEST(RobotLook, TheVerdictSaysWhyTheGameHasNoSuchRobot) {
    // A suit that allows hair.
    const auto standard = [] {
        const auto suit = std::ranges::find(sim::Suits(), "HoodieSkirt", &sim::Suit::name);
        return ChoiceOf(sim::WardrobeStyle::Standard, *suit, "Body_Face0", "Body_Jaw0", "Body_Ears0", "Body_Hair1");
    };
    const auto at = [](sim::WardrobeSlot slot) { return static_cast<std::size_t>(slot); };
    using enum sim::WardrobeSlot;

    RobotChoice whole = standard();
    EXPECT_TRUE(JudgeRobot(whole).GameHasIt());
    whole.slots[at(Hair)] = {};
    EXPECT_TRUE(JudgeRobot(whole).GameHasIt()) << "a robot may have no hair";

    RobotChoice mixed = standard();
    mixed.slots[at(Legs)] = "Body_Legs_Heavy";
    EXPECT_TRUE(JudgeRobot(mixed).mixedStyles);

    RobotChoice handless = standard();
    handless.slots[at(LeftHand)] = {};
    EXPECT_TRUE(JudgeRobot(handless).partMissing);

    RobotChoice undressed = standard();
    undressed.garments.pop_back();
    EXPECT_TRUE(JudgeRobot(undressed).noSuit);

    const auto suit = std::ranges::find(sim::Suits(), false, &sim::Suit::hairAllowed);
    ASSERT_NE(suit, sim::Suits().end());
    RobotChoice hooded = standard();
    hooded.garments = suit->garments;
    EXPECT_TRUE(JudgeRobot(hooded).hairHidden);

    const auto clear = std::ranges::find(sim::Suits(), "RainRunner", &sim::Suit::name);
    ASSERT_NE(clear, sim::Suits().end());
    RobotChoice raincoat = standard();
    raincoat.garments = clear->garments;
    EXPECT_TRUE(JudgeRobot(raincoat).notForNewRobots);
    RobotChoice courier = standard();  // REQ-328
    courier.garments = sim::CourierUniform().garments;
    EXPECT_TRUE(JudgeRobot(courier).notForNewRobots);
    EXPECT_FALSE(JudgeRobot(courier).noSuit);
}

}  // namespace
}  // namespace mechapunk
