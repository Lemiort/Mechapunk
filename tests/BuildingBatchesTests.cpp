// REQ-286
// What of a building is drawn at each level (BuildingBatches.hpp): the parts
// that need no graphics card.

#include <gtest/gtest.h>

#include <algorithm>
#include <vector>

#include "BuildingBatches.hpp"

namespace {

using namespace mechapunk;

struct Split {
    std::vector<KitPiece> all;
    std::vector<KitPiece> always;
    std::vector<KitPiece> detail;
};

Split SplitOf(LabStyle style, std::uint64_t seed) {
    KitParams params = DefaultsOf(style);
    params.seed = seed;
    params = Clamped(params);
    Split split{.all = GenerateBuilding(params)};
    split.always = split.all;
    split.detail = TakeDetail(params, split.always);
    return split;
}

}  // namespace

TEST(BuildingBatches, OnlyFramesAreLeftOutOfTheMediumLevel) {
    for (int style = 0; style < kLabStyles; ++style) {
        for (const std::uint64_t seed : {1U, 7U, 23U}) {
            const Split split = SplitOf(static_cast<LabStyle>(style), seed);
            // Every piece is in one of the two, once.
            EXPECT_EQ(split.always.size() + split.detail.size(), split.all.size());
            EXPECT_FALSE(split.always.empty());
            EXPECT_TRUE(std::ranges::all_of(split.detail, [](const KitPiece& piece) { return piece.kind == PieceKind::Frame; }))
                << RulesOf(static_cast<LabStyle>(style)).name;
        }
    }
}

TEST(BuildingBatches, WindowsWallsAndSignsAreAlwaysDrawn) {
    for (int style = 0; style < kLabStyles; ++style) {
        const Split split = SplitOf(static_cast<LabStyle>(style), 7);
        for (const PieceKind kind : {PieceKind::Glass, PieceKind::Wall, PieceKind::Neon, PieceKind::Sign, PieceKind::Clutter}) {
            const auto of = [kind](const KitPiece& piece) { return piece.kind == kind; };
            EXPECT_EQ(std::ranges::count_if(split.always, of), std::ranges::count_if(split.all, of));
        }
    }
}

TEST(BuildingBatches, AFrameAboveTheRoofStays) {
    const KitParams params = Clamped(DefaultsOf(LabStyle::OfficeTower));
    const float roof = static_cast<float>(params.floors) * params.floorHeight;
    const auto frame = [](float bottom, float top) {
        return KitPiece{.minimum = {-0.1F, bottom, -0.1F}, .maximum = {0.1F, top, 0.1F}, .kind = PieceKind::Frame};
    };
    std::vector<KitPiece> pieces{frame(roof + 0.5F, roof + 6.0F), frame(1.0F, 3.0F)};
    const std::vector<KitPiece> detail = TakeDetail(params, pieces);
    ASSERT_EQ(pieces.size(), 1U);
    EXPECT_GT(pieces.front().minimum.y, roof);
    EXPECT_EQ(detail.size(), 1U);
}

// REQ-116
TEST(BuildingBatches, EachLevelDrawsItsParts) {
    EXPECT_EQ(PartsAt(BuildingLevel::Full, false), (PartsDrawn{.always = true, .detail = true}));
    EXPECT_EQ(PartsAt(BuildingLevel::Medium, false), (PartsDrawn{.always = true, .detail = false}));
    for (const BuildingLevel level : {BuildingLevel::Full, BuildingLevel::Medium, BuildingLevel::Simple}) {
        EXPECT_EQ(PartsAt(level, true), PartsDrawn{});
    }
}
