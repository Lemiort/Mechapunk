// REQ-359
// What furniture and goods are made of (FurnitureLook.hpp).

#include <gtest/gtest.h>

#include <algorithm>
#include <cstdint>
#include <optional>

#include "FurnitureLook.hpp"

using namespace mechapunk;

TEST(FurnitureLook, OnlyGlassAndPolishedMetalMirror) {
    for (const Finish finish : {Finish::Gloss, Finish::Metal, Finish::Lacquer, Finish::CarPaint}) {
        EXPECT_LE(ValuesOf(finish).roughness, kMirrorWhole);
    }
    for (const Finish finish : {Finish::Matte, Finish::Satin, Finish::Paper, Finish::Wood, Finish::Plastic, Finish::Ceramic}) {
        EXPECT_GE(ValuesOf(finish).roughness, kMirrorNone) << static_cast<int>(finish);
    }
}

TEST(FurnitureLook, EveryPieceOfFurnitureIsMadeOfSomething) {
    for (int at = static_cast<int>(Ornament::Bed); at < kOrnaments; ++at) {
        const auto ornament = static_cast<Ornament>(at);
        // The building's own, painted as it is; and glass.
        if (ornament == Ornament::DoorFrame || ornament == Ornament::Door || ornament == Ornament::Emblem ||
            ornament == Ornament::Bottle) {
            continue;
        }
        for (std::uint32_t index = 0; index < 60; ++index) {
            const std::optional<Made> made = MadeOf(ornament, index);
            ASSERT_TRUE(made) << OrnamentName(ornament);
            EXPECT_GE(ValuesOf(made->finish).roughness, kMirrorNone) << OrnamentName(ornament);
            EXPECT_LE(std::max({made->color.r, made->color.g, made->color.b}), 0.5F) << OrnamentName(ornament);
        }
    }
}

TEST(FurnitureLook, BoxesAreCardboardWithPaperLabels) {
    for (const Ornament box : {Ornament::Carton, Ornament::CartonOpen, Ornament::ShoppingBag}) {
        ASSERT_TRUE(MadeOf(box, 0));
        EXPECT_EQ(MadeOf(box, 0)->finish, Finish::Paper);
        EXPECT_EQ(PrintOf(box), Finish::Paper);
        // Smooth, as a box is outside: no flutes, no blotches (REQ-360).
        EXPECT_EQ(MadeOf(box, 0)->pattern, Pattern::None);
    }
}

// REQ-360
TEST(FurnitureLook, BareWoodShowsItsGrainAndPaintDoesNot) {
    for (std::uint32_t index = 0; index < 12; ++index) {
        EXPECT_EQ(MadeOf(Ornament::Table, index)->pattern, Pattern::Wood);
        EXPECT_EQ(MadeOf(Ornament::BarCounter, index)->pattern, Pattern::Wood);
        EXPECT_EQ(MadeOf(Ornament::Rack, index)->pattern, Pattern::None);
        EXPECT_EQ(MadeOf(Ornament::Chair, index)->pattern, Pattern::None);
    }
    // Oak, white paint, walnut, sage paint: the grain of a tall piece runs up.
    EXPECT_EQ(MadeOf(Ornament::Wardrobe, 0)->pattern, Pattern::WoodUpright);
    EXPECT_EQ(MadeOf(Ornament::Wardrobe, 1)->pattern, Pattern::None);
}
