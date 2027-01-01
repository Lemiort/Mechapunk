// REQ-259: what an object draws, as the game and the viewer both draw it.

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <limits>
#include <map>
#include <sstream>
#include <string>
#include <vector>

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <gtest/gtest.h>

#include "ObjectDraws.hpp"
#include "SignAds.hpp"

using namespace mechapunk;

namespace {

const std::filesystem::path kAssets{MECHAPUNK_ASSET_DIR};

DrawBounds ObjBounds(const std::string& mesh) {
    std::ifstream in(kAssets / (mesh + ".obj"));
    DrawBounds bounds{.minimum = glm::vec3(std::numeric_limits<float>::max()),
                      .maximum = glm::vec3(std::numeric_limits<float>::lowest())};
    for (std::string line; std::getline(in, line);) {
        if (line.starts_with("v ")) {
            std::istringstream words(line.substr(2));
            glm::vec3 at;
            words >> at.x >> at.y >> at.z;
            bounds.minimum = glm::min(bounds.minimum, at);
            bounds.maximum = glm::max(bounds.maximum, at);
        }
    }
    return bounds;
}

// The sides of triangles that have no neighbour running the other way: at a
// hole, or where a part is turned inside out.
int LooseSides(const std::string& mesh) {
    std::ifstream in(kAssets / (mesh + ".obj"));
    std::map<std::pair<int, int>, int> sides;
    for (std::string line; std::getline(in, line);) {
        if (!line.starts_with("f ")) {
            continue;
        }
        std::istringstream words(line.substr(2));
        std::vector<int> corners;
        for (std::string word; words >> word;) {
            corners.push_back(std::stoi(word));
        }
        for (std::size_t k = 0; k < corners.size(); ++k) {
            ++sides[{corners[k], corners[(k + 1) % corners.size()]}];
        }
    }
    EXPECT_FALSE(sides.empty()) << mesh;
    return static_cast<int>(std::ranges::count_if(sides, [&](const auto& side) {
        const auto other = sides.find({side.first.second, side.first.first});
        return side.second != 1 || other == sides.end();
    }));
}

// The space inside: less than nothing when the outside faces in.
float SpaceInside(const std::string& mesh) {
    std::ifstream in(kAssets / (mesh + ".obj"));
    std::vector<glm::vec3> points;
    float space = 0.0F;
    for (std::string line; std::getline(in, line);) {
        std::istringstream words(line.substr(std::min<std::size_t>(line.size(), 2)));
        if (line.starts_with("v ")) {
            glm::vec3 at;
            words >> at.x >> at.y >> at.z;
            points.push_back(at);
        } else if (line.starts_with("f ")) {
            std::vector<glm::vec3> corners;
            for (std::string word; words >> word;) {
                corners.push_back(points.at(static_cast<std::size_t>(std::stoi(word)) - 1));
            }
            for (std::size_t k = 2; k < corners.size(); ++k) {
                space += glm::dot(corners[0], glm::cross(corners[k - 1], corners[k])) / 6.0F;
            }
        }
    }
    return space;
}

// The meshes as the city view loads them.
const KitMeshes& Meshes() {
    static const KitMeshes meshes = [] {
        KitMeshes made;
        for (std::size_t index = 1; index < kOrnaments; ++index) {
            const std::string name = std::string("models/deco/") + OrnamentName(static_cast<Ornament>(index));
            if (!std::filesystem::exists(kAssets / (name + ".obj"))) {
                continue;
            }
            const DrawBounds own = ObjBounds(name);
            KitMeshBounds bounds{.minimum = own.minimum, .maximum = own.maximum};
            made.accent.at(index) = std::filesystem::exists(kAssets / (name + "_accent.obj"));
            made.soft.at(index) = std::filesystem::exists(kAssets / (name + "_soft.obj"));
            made.dark.at(index) = std::filesystem::exists(kAssets / (name + "_dark.obj"));
            for (const auto& [has, part] : {std::pair{made.soft.at(index), "_soft"}, std::pair{made.dark.at(index), "_dark"}}) {
                if (has) {
                    const DrawBounds own = ObjBounds(name + part);
                    bounds.minimum = glm::min(bounds.minimum, own.minimum);
                    bounds.maximum = glm::max(bounds.maximum, own.maximum);
                }
            }
            made.bounds.at(index) = bounds;
        }
        return made;
    }();
    return meshes;
}

}  // namespace

TEST(ObjectDraws, FurnitureAndPartsAreDrawnAtTheirModelledSize) {
    for (std::size_t index = 1; index < kOrnaments; ++index) {
        const auto ornament = static_cast<Ornament>(index);
        const std::vector<ObjectDraw> draws = OrnamentDraws(ornament, Meshes());
        ASSERT_FALSE(draws.empty()) << OrnamentName(ornament);
        // Every draw is a model that exists, not the box that stands in for one.
        for (const ObjectDraw& draw : draws) {
            EXPECT_TRUE(!draw.mesh.empty() && std::filesystem::exists(kAssets / (draw.mesh + ".obj")))
                << OrnamentName(ornament) << " '" << draw.mesh << "'";
        }
        // The piece itself and its padding fill the box; lit parts lie on it.
        std::vector<ObjectDraw> solid;
        std::ranges::copy_if(draws, std::back_inserter(solid),
                             [](const ObjectDraw& draw) { return !draw.mesh.ends_with("_accent"); });
        const DrawBounds bounds = BoundsOf(solid, ObjBounds);
        const ModelSize size = ModelSizeOf(ornament);
        const glm::vec3 wide = bounds.maximum - bounds.minimum;
        EXPECT_NEAR(wide.x, size.width, 0.01F) << OrnamentName(ornament);
        EXPECT_NEAR(wide.y, size.height, 0.01F) << OrnamentName(ornament);
        EXPECT_NEAR(wide.z, size.depth, 0.01F) << OrnamentName(ornament);
        EXPECT_NEAR(bounds.minimum.y, size.lift, 0.01F) << OrnamentName(ornament);
    }
}

TEST(ObjectDraws, ABedIsPaddedInFabric) {
    const std::vector<ObjectDraw> draws = OrnamentDraws(Ornament::Bed, Meshes());
    EXPECT_TRUE(std::ranges::any_of(draws, [](const ObjectDraw& draw) { return draw.pattern == Pattern::Fabric; }));
}

TEST(ObjectDraws, EveryPropDrawsSomethingOfItsSize) {
    for (std::size_t index = 0; index < kPropKinds; ++index) {
        const std::vector<ObjectDraw> draws = PropDraws(static_cast<PropKind>(index));
        ASSERT_FALSE(draws.empty()) << index;
        const DrawBounds bounds = BoundsOf(draws, ObjBounds);
        const glm::vec3 wide = bounds.maximum - bounds.minimum;
        EXPECT_LT(std::max({wide.x, wide.y, wide.z}), 8.0F) << index;
        EXPECT_GT(bounds.minimum.y, -0.05F) << index;
    }
}

TEST(ObjectDraws, APropsColorsAreThoseOfItsParts) {
    PropPart part{.color = {0.2F, 0.4F, 0.6F}};
    EXPECT_EQ(LookOfPart(part, glm::vec3(1.0F)).color, part.color);
    part.tinted = true;
    EXPECT_EQ(LookOfPart(part, glm::vec3(1.0F)).color, glm::vec3(1.0F));
    part.glass = true;
    part.glows = true;
    const PartLook look = LookOfPart(part, glm::vec3(1.0F));
    EXPECT_EQ(look.finish, Finish::Gloss);
    EXPECT_GT(look.glow.x, 1.0F);
}

// REQ-350: the food pouch had one half inside out.
TEST(ObjectDraws, SmallGoodsAreClosedWithTheirOutsideOut) {
    for (const Ornament goods : {Ornament::GoodsCan, Ornament::GoodsPouch, Ornament::GoodsCup, Ornament::GoodsCase}) {
        const std::string mesh = std::string("models/deco/") + OrnamentName(goods);
        EXPECT_EQ(LooseSides(mesh), 0) << mesh;
        EXPECT_GT(SpaceInside(mesh), 0.0F) << mesh;
    }
}

TEST(ObjectDraws, GlassIsSeeThrough) {
    bool glass = false;
    for (std::size_t index = 0; index < kPropKinds; ++index) {
        for (const ObjectDraw& draw : PropDraws(static_cast<PropKind>(index))) {
            EXPECT_EQ(draw.opacity, draw.glass ? kGlassOpacity : 1.0F);
            glass = glass || draw.glass;
        }
    }
    EXPECT_TRUE(glass);
}

TEST(ObjectDraws, ASiteAndAParkAreDrawnWhole) {
    const std::vector<ObjectDraw> site = SiteDraws(3, 20, 16);
    EXPECT_EQ(site.size(), SiteBoxes(3, 3.0F, 20, 16).size());
    const sim::LandRect lot{.x0 = 0, .z0 = 0, .x1 = 40, .z1 = 24};
    sim::Pcg32 first = sim::Pcg32::FromSeed(7, 3);
    sim::Pcg32 second = sim::Pcg32::FromSeed(7, 3);
    std::size_t parts = 2;  // The grass and the path.
    for (const ParkProp& prop : ShapeOfPark(lot, first).props) {
        parts += Prop(prop.kind).size();
    }
    EXPECT_EQ(ParkDraws(lot, second).size(), parts);
}

TEST(ObjectDraws, ASiteHasOnePlateAFloor) {
    const std::vector<SiteBox> boxes = SiteBoxes(5, 3.0F, 20, 16);
    const auto plates = std::ranges::count_if(boxes, [](const SiteBox& box) {
        return box.minimum.x == -10.0F && box.maximum.x == 10.0F && box.minimum.z == -8.0F && box.maximum.z == 8.0F;
    });
    EXPECT_EQ(plates, 5);
}

TEST(ObjectDraws, TheSameSeedGivesTheSamePark) {
    const sim::LandRect lot{.x0 = 0, .z0 = 0, .x1 = 40, .z1 = 24};
    sim::Pcg32 first = sim::Pcg32::FromSeed(7, 3);
    sim::Pcg32 second = sim::Pcg32::FromSeed(7, 3);
    const ParkShape a = ShapeOfPark(lot, first);
    const ParkShape b = ShapeOfPark(lot, second);
    ASSERT_EQ(a.props.size(), b.props.size());
    for (std::size_t index = 0; index < a.props.size(); ++index) {
        EXPECT_EQ(a.props[index].offset, b.props[index].offset);
        EXPECT_EQ(a.props[index].yawDegrees, b.props[index].yawDegrees);
    }
}

// The parks of saved cities are drawn from their seeds: the order of the random
// draws must not move.
TEST(ObjectDraws, AParkIsTheOneItsSeedAlwaysGave) {
    sim::Pcg32 random = sim::Pcg32::FromSeed(7, 3);
    const ParkShape park = ShapeOfPark({.x0 = 0, .z0 = 0, .x1 = 40, .z1 = 24}, random);
    ASSERT_EQ(park.props.size(), 9U);
    EXPECT_NEAR(park.props[0].offset.x, 1.8F, 1e-4F);
    EXPECT_NEAR(park.props[0].offset.z, 10.0F, 1e-4F);
    EXPECT_EQ(park.props[0].yawDegrees, 170.0F);
}

TEST(ObjectDraws, ASignWearsItsPosterInItsShape) {
    for (int poster = 0; poster < kSignAds; ++poster) {
        const std::vector<ObjectDraw> draws = SignDraws(poster);
        ASSERT_EQ(draws.size(), 1U);
        EXPECT_EQ(draws.front().poster, poster);
        const glm::vec3 size = draws.front().transform.scale;
        EXPECT_EQ(SignAd(1, 0, glm::vec3(0.0F), size) % 4, poster % 4);
    }
}
