// REQ-278: the wardrobe's tables and the look a robot is drawn with.
#include <gtest/gtest.h>

#include <cstdint>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "mechapunk/sim/Wardrobe.hpp"

namespace sim = mechapunk::sim;

namespace {

const sim::Design* FindDesign(std::string_view name) {
    for (const sim::Design& design : sim::Designs()) {
        if (design.name == name) {
            return &design;
        }
    }
    return nullptr;
}

std::size_t DesignsInSlot(sim::WardrobeSlot slot) {
    std::size_t count = 0;
    for (const sim::Design& design : sim::Designs()) {
        if (design.slot == slot) {
            ++count;
        }
    }
    return count;
}

bool IsDesignInSlot(std::string_view name, sim::WardrobeSlot slot) {
    const sim::Design* design = FindDesign(name);
    return design != nullptr && design->slot == slot;
}

bool SuitWears(const sim::Suit& suit, std::string_view garment) {
    for (std::string_view worn : suit.garments) {
        if (worn == garment) {
            return true;
        }
    }
    return false;
}

std::vector<std::string_view> FindSuitGarments(std::string_view suitName) {
    for (const sim::Suit& suit : sim::Suits()) {
        if (suit.name == suitName) {
            return std::vector<std::string_view>(suit.garments.begin(),
                                                 suit.garments.end());
        }
    }
    return {};
}

// The head designs and the style's body designs a robot of `style` wears,
// for FindOutfit's set of designs.
std::vector<std::string_view> BodyDesigns(sim::WardrobeStyle style) {
    std::vector<std::string_view> designs{
        "Body_Face0", "Body_Jaw0", "Body_Ears0",
    };
    for (const sim::Design& design : sim::Designs()) {
        if (design.kind == sim::ItemKind::BodyPart && design.style == style &&
            design.slot != sim::WardrobeSlot::Hair) {
            designs.push_back(design.name);
        }
    }
    return designs;
}

}  // namespace

// Every design has a name of its own: four faces, four jaws, two pairs of
// ears and four hairs multiply the outfits, one design per style per body
// slot, and every garment of the export is a design.
// REQ-278
TEST(Wardrobe, EveryDesignHasItsOwnName) {
    std::set<std::string_view> names;
    std::size_t bodyParts = 0;
    std::size_t garments = 0;
    for (const sim::Design& design : sim::Designs()) {
        EXPECT_FALSE(design.name.empty());
        EXPECT_TRUE(names.insert(design.name).second)
            << "a design is named twice: " << design.name;
        if (design.kind == sim::ItemKind::BodyPart) {
            ++bodyParts;
        } else if (design.kind == sim::ItemKind::Garment) {
            ++garments;
        } else {
            FAIL() << "a design is neither a body part nor a garment: "
                   << design.name;
        }
    }
    EXPECT_EQ(DesignsInSlot(sim::WardrobeSlot::Face), 4U);
    EXPECT_EQ(DesignsInSlot(sim::WardrobeSlot::Jaw), 4U);
    EXPECT_EQ(DesignsInSlot(sim::WardrobeSlot::Ears), 2U);
    EXPECT_EQ(DesignsInSlot(sim::WardrobeSlot::Hair), 4U);
    // Torso, Arms, LeftHand, RightHand and Legs carry four each (one per
    // style) and the four head slots carry fourteen: 34 body parts.
    EXPECT_EQ(bodyParts, 34U);
    // The export's 45 garment labels, Evening gown and the Monk's included.
    EXPECT_EQ(garments, 45U);
    EXPECT_EQ(sim::Designs().size(), 79U);
}

// Every suit and outfit names existing designs: a suit's garments are
// garment designs, and an outfit's suit is one of the table's.
// REQ-278
TEST(Wardrobe, SuitsAndOutfitsNameExistingDesigns) {
    for (const sim::Suit& suit : sim::Suits()) {
        ASSERT_FALSE(suit.garments.empty()) << suit.name << " wears nothing";
        for (std::string_view garment : suit.garments) {
            const sim::Design* design = FindDesign(garment);
            ASSERT_NE(design, nullptr)
                << suit.name << " wears an unknown design: " << garment;
            EXPECT_EQ(design->kind, sim::ItemKind::Garment)
                << garment << " is not a garment";
        }
    }
    for (const sim::Outfit& outfit : sim::Outfits()) {
        bool suitIsKnown = false;
        for (const sim::Suit& suit : sim::Suits()) {
            if (suit.name == outfit.suit->name) {
                suitIsKnown = true;
                break;
            }
        }
        EXPECT_TRUE(suitIsKnown) << "an outfit names an unknown suit";
    }
}

// There are 68 outfits and 60 for new robots: 16 suits on all four styles
// and four single styles, less the clear raincoat's and the courier uniform's.
// REQ-278
TEST(Wardrobe, ThereAre68OutfitsAnd60ForNewRobots) {
    EXPECT_EQ(sim::Outfits().size(), 68U);
    EXPECT_EQ(sim::OutfitsForNewRobots().size(), 60U);
    EXPECT_EQ(sim::Suits().size(), 20U);
}

// The clear raincoat's 4 and the courier uniform's 4 are the ones left out:
// new robots get every other outfit (research.md R10, REQ-328).
// REQ-278
TEST(Wardrobe, TheClearRaincoatAndTheCourierUniformAreLeftOut) {
    std::set<std::pair<sim::WardrobeStyle, std::string_view>> given;
    for (const sim::Outfit& outfit : sim::OutfitsForNewRobots()) {
        given.insert({outfit.style, outfit.suit->name});
    }
    std::size_t leftOut = 0;
    for (const sim::Outfit& outfit : sim::Outfits()) {
        const bool special = SuitWears(*outfit.suit, "Clear raincoat") ||
                             outfit.suit == &sim::CourierUniform();
        const bool isGiven =
            given.count({outfit.style, outfit.suit->name}) > 0;
        EXPECT_EQ(isGiven, !special)
            << outfit.suit->name << " is given to new robots wrongly";
        if (!isGiven) {
            ++leftOut;
        }
    }
    EXPECT_EQ(leftOut, 8U);
}

// A look chosen for a robot is always a valid outfit of one style: the
// outfit is the table's, the head designs are their slots', and the outfit's
// style picks exactly one design per style slot.
// REQ-278
TEST(Wardrobe, ALookIsAlwaysAValidOutfitOfOneStyle) {
    const sim::WardrobeSlot styleSlots[] = {
        sim::WardrobeSlot::Torso, sim::WardrobeSlot::Arms,
        sim::WardrobeSlot::LeftHand, sim::WardrobeSlot::RightHand,
        sim::WardrobeSlot::Legs,
    };
    for (std::uint64_t robotId = 1; robotId <= 200; ++robotId) {
        const sim::Look look = sim::ChooseLook(7, robotId);
        ASSERT_NE(look.outfit, nullptr);
        bool outfitIsKnown = false;
        for (const sim::Outfit& outfit : sim::OutfitsForNewRobots()) {
            if (outfit.style == look.outfit->style &&
                outfit.suit == look.outfit->suit) {
                outfitIsKnown = true;
                break;
            }
        }
        ASSERT_TRUE(outfitIsKnown) << "robot " << robotId
                                   << " wears an outfit outside the table";
        EXPECT_TRUE(IsDesignInSlot(look.face, sim::WardrobeSlot::Face));
        EXPECT_TRUE(IsDesignInSlot(look.jaw, sim::WardrobeSlot::Jaw));
        EXPECT_TRUE(IsDesignInSlot(look.ears, sim::WardrobeSlot::Ears));
        if (!look.hair.empty()) {
            EXPECT_TRUE(IsDesignInSlot(look.hair, sim::WardrobeSlot::Hair));
        }
        for (sim::WardrobeSlot slot : styleSlots) {
            std::size_t ofStyle = 0;
            for (const sim::Design& design : sim::Designs()) {
                if (design.slot == slot && design.style == look.outfit->style) {
                    ++ofStyle;
                }
            }
            EXPECT_EQ(ofStyle, 1U) << "a style slot has not exactly one design "
                                   << "of the outfit's style";
        }
    }
}

// The same seed and id always give the same look.
// REQ-278
TEST(Wardrobe, TheSameSeedAndIdAlwaysGiveTheSameLook) {
    for (std::uint64_t robotId = 1; robotId <= 50; ++robotId) {
        const sim::Look first = sim::ChooseLook(7, robotId);
        const sim::Look second = sim::ChooseLook(7, robotId);
        EXPECT_EQ(first.outfit, second.outfit);
        EXPECT_EQ(first.face, second.face);
        EXPECT_EQ(first.jaw, second.jaw);
        EXPECT_EQ(first.ears, second.ears);
        EXPECT_EQ(first.hair, second.hair);
    }
}

// Over 1,000 robots every outfit for new robots appears (seed 7 covers all
// 60 within 247 robots).
// REQ-278
TEST(Wardrobe, OverAThousandRobotsEveryOutfitForNewRobotsAppears) {
    std::set<std::pair<sim::WardrobeStyle, std::string_view>> seen;
    for (std::uint64_t robotId = 1; robotId <= 1000; ++robotId) {
        const sim::Look look = sim::ChooseLook(7, robotId);
        seen.insert({look.outfit->style, look.outfit->suit->name});
    }
    EXPECT_EQ(seen.size(), sim::OutfitsForNewRobots().size());
    for (const sim::Outfit& outfit : sim::OutfitsForNewRobots()) {
        EXPECT_TRUE(seen.count({outfit.style, outfit.suit->name}) > 0)
            << outfit.suit->name << " never appears on a new robot";
    }
}

// A suit that hides the hair comes without hair (research.md R13): the hat
// and hood suits are bare-headed, and hair is not switched off everywhere.
// REQ-278
TEST(Wardrobe, ASuitThatHidesTheHairComesWithoutHair) {
    std::size_t withHair = 0;
    for (std::uint64_t robotId = 1; robotId <= 1000; ++robotId) {
        const sim::Look look = sim::ChooseLook(7, robotId);
        if (!look.outfit->suit->hairAllowed) {
            EXPECT_TRUE(look.hair.empty())
                << look.outfit->suit->name << " hides the hair but the robot "
                << "was drawn with some";
        } else if (!look.hair.empty()) {
            ++withHair;
        }
    }
    // At seed 7, 429 of 1000 robots end up with hair.
    EXPECT_GT(withHair, 0U);
}

// Finding the outfit for a set of designs: a robot's body parts and garments
// together name one outfit; styles that disagree, garments no suit wears and
// a suit on a style it is not made for are no outfit.
// REQ-278
TEST(Wardrobe, TheOutfitIsFoundForASetOfDesigns) {
    std::vector<std::string_view> street = BodyDesigns(sim::WardrobeStyle::Standard);
    for (std::string_view garment :
         FindSuitGarments("Street")) {
        street.push_back(garment);
    }
    const std::optional<sim::Outfit> found = sim::FindOutfit(street);
    ASSERT_TRUE(found.has_value());
    EXPECT_EQ(found->suit->name, "Street");
    EXPECT_TRUE(found->style == sim::WardrobeStyle::Standard);

    // Styles that disagree are no outfit.
    std::vector<std::string_view> mixed =
        BodyDesigns(sim::WardrobeStyle::Standard);
    mixed.push_back("Body_Torso_Heavy");
    for (std::string_view garment : FindSuitGarments("Street")) {
        mixed.push_back(garment);
    }
    EXPECT_FALSE(sim::FindOutfit(mixed).has_value());

    // Garments no suit wears are no outfit.
    std::vector<std::string_view> odd = BodyDesigns(sim::WardrobeStyle::Light);
    odd.push_back("Evening gown");
    EXPECT_FALSE(sim::FindOutfit(odd).has_value());

    // The Detective suit is made for Standard only, so Heavy is no outfit.
    std::vector<std::string_view> detective = BodyDesigns(sim::WardrobeStyle::Heavy);
    for (std::string_view garment : FindSuitGarments("Detective")) {
        detective.push_back(garment);
    }
    EXPECT_FALSE(sim::FindOutfit(detective).has_value());
}

// In the uniform a robot keeps its own head and body and wears the uniform's
// outfit of its own style, whatever clothes it owns.
// REQ-328
TEST(Wardrobe, EveryRobotFitsTheCourierUniform) {
    for (std::uint64_t robotId = 1; robotId <= 200; ++robotId) {
        std::vector<std::string_view> own;
        std::set<std::string_view> body;
        for (const sim::WornDesign& worn : sim::LookItems(7, sim::EntityId{robotId})) {
            own.push_back(worn.design);
            if (worn.kind == sim::ItemKind::BodyPart) {
                body.insert(worn.design);
            }
        }
        const std::vector<std::string_view> dressed = sim::InCourierUniform(own);
        const auto outfit = sim::FindOutfit(dressed);
        ASSERT_TRUE(outfit.has_value()) << "robot " << robotId;
        EXPECT_EQ(outfit->suit, &sim::CourierUniform());
        EXPECT_EQ(outfit->style, sim::ChooseLook(7, robotId).outfit->style);
        EXPECT_EQ(dressed.size(), body.size() + sim::CourierUniform().garments.size());
        for (const std::string_view part : body) {
            EXPECT_TRUE(std::set<std::string_view>(dressed.begin(), dressed.end()).contains(part)) << part;
        }
    }
}
