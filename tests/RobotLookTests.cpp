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

}  // namespace
}  // namespace mechapunk
