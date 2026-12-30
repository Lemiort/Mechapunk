// REQ-295: a robot's parts and clothes as things of their own.
#include <gtest/gtest.h>

#include <algorithm>
#include <filesystem>
#include <limits>
#include <string>

#include "LooseParts.hpp"
#include "RobotCrowds.hpp"
#include "mechapunk/sim/Wardrobe.hpp"

namespace mechapunk {
namespace {

const std::filesystem::path kRobots{MECHAPUNK_ROBOT_DIR};

const RobotCatalogue& Catalogue() {
    static const RobotCatalogue catalogue = *ReadRobotCatalogue(kRobots / "catalogue.json");
    return catalogue;
}

// REQ-316: clothes worn one inside the other share fits cut to go together.
TEST(RobotCrowds, TheSharedFitsAreInTheCatalogue) {
    std::size_t chosen = 0;
    for (const RobotCataloguePart& part : Catalogue().parts) {
        const std::size_t shared = SharedFitOf(part.name, part.fits);
        ASSERT_LT(shared, part.fits.size()) << part.name;
        if (part.name == "NetrunnerBodysuit" || part.name == "TechwearTrousers") {
            ++chosen;
            EXPECT_EQ(part.fits[shared], part.name == "TechwearTrousers"
                                             ? "Standard"
                                             : "Standard_underStreetSneakers_underTechwearTrousers");
        } else {
            EXPECT_EQ(shared, 0U) << part.name;
        }
    }
    EXPECT_EQ(chosen, 2U);
}

struct Box {
    glm::vec3 low{std::numeric_limits<float>::max()};
    glm::vec3 high{std::numeric_limits<float>::lowest()};
};

// The box round what the item's first level draws.
Box Drawn(const LooseItem& item) {
    Box box;
    for (const LoosePiece& piece : item.pieces) {
        const ModelPart& part = piece.model.parts.at(0);
        for (std::size_t index = part.firstIndex; index < part.firstIndex + part.indexCount; ++index) {
            const auto& at = piece.model.vertices.at(piece.model.indices.at(index)).position;
            box.low = {std::min(box.low.x, at[0]), std::min(box.low.y, at[1]), std::min(box.low.z, at[2])};
            box.high = {std::max(box.high.x, at[0]), std::max(box.high.y, at[1]), std::max(box.high.z, at[2])};
        }
    }
    return box;
}

TEST(LooseParts, EveryDesignLiesOnTheGroundOverItsPlace) {
    ASSERT_EQ(sim::Designs().size(), 79U);
    for (const sim::Design& design : sim::Designs()) {
        const auto item = MakeLooseItem(Catalogue(), kRobots, design.name);
        ASSERT_TRUE(item.has_value()) << design.name << ": " << item.error();
        ASSERT_FALSE(item->pieces.empty()) << design.name;
        for (const LoosePiece& piece : item->pieces) {
            EXPECT_TRUE(piece.model.skin.empty()) << design.name;
        }
        const Box box = Drawn(*item);
        EXPECT_NEAR(box.low.y, 0.0F, 1e-4F) << design.name;
        EXPECT_NEAR(box.low.x + box.high.x, 0.0F, 1e-4F) << design.name;
        EXPECT_NEAR(box.low.z + box.high.z, 0.0F, 1e-4F) << design.name;
        // No larger than a robot.
        for (int axis = 0; axis < 3; ++axis) {
            EXPECT_GT(box.high[axis] - box.low[axis], 0.0F) << design.name;
            EXPECT_LT(box.high[axis] - box.low[axis], 2.0F) << design.name;
        }
    }
}

// A robot facing +Z has its left at +X.
TEST(LooseParts, ArmsAreAPairAndAHandIsOnItsOwnSide) {
    const auto side = [](std::string_view design) {
        const auto item = MakeLooseItem(Catalogue(), kRobots, design);
        const Box box = Drawn(item.value());
        return std::pair{box.low.x - item->shift.x, box.high.x - item->shift.x};
    };
    for (const std::string style : {"Standard", "Heavy", "Light", "Feminine"}) {
        const auto arms = side("Body_Arms_" + style);
        EXPECT_LT(arms.first, -0.1F) << style;
        EXPECT_GT(arms.second, 0.1F) << style;
        EXPECT_GT(side("Body_LeftHand_" + style).first, 0.0F) << style;
        EXPECT_LT(side("Body_RightHand_" + style).second, 0.0F) << style;
    }
}

// A garment takes its plain fit, and keeps the levels its file has.
TEST(LooseParts, AGarmentTakesThePlainFitAndTheFilesLevels) {
    const std::string design = "Street hoodie";
    const auto item = MakeLooseItem(Catalogue(), kRobots, design);
    ASSERT_TRUE(item.has_value()) << item.error();
    const LoosePiece& piece = item->pieces.at(0);
    const auto file = ReadRobotPartFile(kRobots / piece.entry.file, Catalogue().joints.size());
    ASSERT_TRUE(file.has_value()) << file.error();
    const auto plain = std::ranges::find(piece.entry.fits, "Standard");
    ASSERT_NE(plain, piece.entry.fits.end());
    const RobotFit& fit = file->fits.at(static_cast<std::size_t>(plain - piece.entry.fits.begin()));
    ASSERT_EQ(piece.model.vertices.size(), fit.positions.size());
    for (std::size_t vertex = 0; vertex < fit.positions.size(); vertex += 97) {
        for (int axis = 0; axis < 3; ++axis) {
            EXPECT_NEAR(piece.model.vertices[vertex].position[static_cast<std::size_t>(axis)],
                        fit.positions[vertex][axis] + item->shift[axis], 1e-5F);
        }
    }
    std::size_t levels = 0;
    while (levels < file->levels.size() && file->levels[levels].indexCount > 0) {
        ++levels;
    }
    ASSERT_EQ(piece.model.lods.size(), levels - 1);
    for (std::size_t level = 1; level < levels; ++level) {
        EXPECT_EQ(piece.model.lods[level - 1].parts.at(0).indexCount, file->levels[level].indexCount);
    }
}

TEST(LooseParts, ADesignNobodyKnowsIsRefused) {
    EXPECT_FALSE(MakeLooseItem(Catalogue(), kRobots, "Body_Tail").has_value());
}

}  // namespace
}  // namespace mechapunk
