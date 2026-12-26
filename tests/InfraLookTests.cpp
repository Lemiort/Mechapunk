// The metro's infrastructure models (InfraLook.hpp): where each stands, and
// that each model file keeps the frame its placing assumes.

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include <glm/geometric.hpp>

#include "InfraLook.hpp"

namespace {

using glm::vec3;
using mechapunk::InfraItem;
using mechapunk::InfraPiece;

constexpr float kUnit = 0.05F;
constexpr float kNear = 1e-4F;

struct Box {
    vec3 low{1e9F};
    vec3 high{-1e9F};
};

// The bounds of a metro model's OBJ, empty when it is missing.
Box BoundsOf(InfraPiece piece) {
    std::ifstream in(std::filesystem::path{MECHAPUNK_MODEL_DIR} / "metro" /
                     (std::string{mechapunk::InfraPieceName(piece)} + ".obj"));
    Box box;
    std::string line;
    while (std::getline(in, line)) {
        if (line.starts_with("v ")) {
            std::istringstream fields(line.substr(2));
            vec3 vertex;
            fields >> vertex.x >> vertex.y >> vertex.z;
            box.low = glm::min(box.low, vertex);
            box.high = glm::max(box.high, vertex);
        }
    }
    return box;
}

const InfraItem& Find(const std::vector<InfraItem>& items, InfraPiece piece) {
    return *std::ranges::find_if(items, [&](const InfraItem& item) { return item.piece == piece; });
}

}  // namespace

TEST(InfraLook, EveryModelIsExported) {
    for (std::size_t index = 0; index < mechapunk::kInfraPieces; ++index) {
        const Box box = BoundsOf(static_cast<InfraPiece>(index));
        EXPECT_LT(box.low.x, box.high.x) << mechapunk::InfraPieceName(static_cast<InfraPiece>(index))
                                         << ": run python scripts/export_forma.py";
    }
}

TEST(InfraLook, ModelsKeepTheFramesTheyArePlacedBy) {
    // The viaduct and the rail: on the track's height, centred on their span.
    const Box viaduct = BoundsOf(InfraPiece::Viaduct);
    EXPECT_NEAR(viaduct.high.y, 0.0F, 0.002F);
    EXPECT_NEAR(viaduct.high.z - viaduct.low.z, 2.0F, 0.002F);
    EXPECT_NEAR(viaduct.high.x - viaduct.low.x, 3.6F, 0.002F);
    const Box rail = BoundsOf(InfraPiece::Rail);
    EXPECT_NEAR(rail.low.y, 0.0F, 0.002F);
    EXPECT_NEAR(rail.high.y, 0.2F, 0.002F);
    EXPECT_NEAR(rail.high.z - rail.low.z, 1.0F, 0.002F);
    // The pier: the cap hangs from its top, the shaft is a metre, the foot
    // stands on the pavement 0.4 m tall.
    EXPECT_NEAR(BoundsOf(InfraPiece::PierCap).high.y, 0.0F, 0.002F);
    EXPECT_NEAR(BoundsOf(InfraPiece::PierCap).low.y, -1.2F, 0.002F);
    EXPECT_NEAR(BoundsOf(InfraPiece::PierShaft).high.y, 1.0F, 0.002F);
    EXPECT_NEAR(BoundsOf(InfraPiece::PierFoot).high.y, 0.4F, 0.002F);
    // The canopy from the platform's edge outward, its posts inside 3 m.
    EXPECT_GE(BoundsOf(InfraPiece::Canopy).low.x, 0.0F);
    EXPECT_LE(BoundsOf(InfraPiece::Canopy).high.x, 3.4F);
    // The buffer plates are its part nearest the train.
    EXPECT_GT(BoundsOf(InfraPiece::BufferHeads).high.z, BoundsOf(InfraPiece::BufferStop).high.z);
}

TEST(InfraLook, TheViaductStretchesAlongItsSpan) {
    const vec3 from{0.0F, 8.0F * kUnit, 0.0F};
    const vec3 to{6.0F * kUnit, 8.0F * kUnit, 0.0F};
    const InfraItem item = mechapunk::ViaductBetween(from, to, 3.6F, kUnit);
    EXPECT_NEAR(item.transform.position.x, 3.0F * kUnit, kNear);
    EXPECT_NEAR(item.transform.rotationDegrees.y, 90.0F, kNear);
    // A 2 m model drawn 6 m long, at its modelled width.
    EXPECT_NEAR(item.transform.scale.z * 2.0F, 6.0F * kUnit, kNear);
    EXPECT_NEAR(item.transform.scale.x, kUnit, kNear);
    EXPECT_NEAR(mechapunk::RailBetween(from, to, kUnit).transform.scale.z, 6.0F * kUnit, kNear);
}

// REQ-290
TEST(InfraLook, TheFarBeamHasTheSpansEndsWidthAndHeight) {
    const Box model = BoundsOf(InfraPiece::Viaduct);
    // Level, turned, and up a ramp.
    for (const vec3 to : {vec3{0.0F, 8.0F, 6.0F}, vec3{6.0F, 8.0F, 0.0F}, vec3{4.0F, 8.8F, -5.0F}}) {
        const InfraItem span = mechapunk::ViaductBetween(vec3{0.0F, 8.0F, 0.0F} * kUnit, to * kUnit, 3.4F, kUnit);
        const glm::mat4 real = span.transform.ModelMatrix();
        const glm::mat4 beam = mechapunk::BeamOf(span).ModelMatrix();
        // The unit cube, which stands on its base, against the model's box.
        for (const float x : {0.0F, 1.0F}) {
            for (const float y : {0.0F, 1.0F}) {
                for (const float z : {0.0F, 1.0F}) {
                    const vec3 at = beam * glm::vec4{x - 0.5F, y, z - 0.5F, 1.0F};
                    const vec3 wanted = real * glm::vec4{glm::mix(model.low, model.high, vec3{x, y, z}), 1.0F};
                    EXPECT_NEAR(glm::distance(at, wanted), 0.0F, 0.01F * kUnit);
                }
            }
        }
    }
}

TEST(InfraLook, APierReachesFromThePavementToTheDeck) {
    const vec3 top{1.0F, 8.0F * kUnit, 2.0F};
    const std::vector<InfraItem> pier = mechapunk::PierUnder(top, vec3{0.0F, 0.0F, 1.0F}, 0.7F, kUnit);
    const InfraItem& cap = Find(pier, InfraPiece::PierCap);
    const InfraItem& shaft = Find(pier, InfraPiece::PierShaft);
    const InfraItem& foot = Find(pier, InfraPiece::PierFoot);
    EXPECT_NEAR(cap.transform.position.y, 7.3F * kUnit, kNear);
    EXPECT_NEAR(foot.transform.position.y, 0.0F, kNear);
    EXPECT_NEAR(shaft.transform.position.y, 0.4F * kUnit, kNear);
    EXPECT_NEAR(shaft.transform.position.y + shaft.transform.scale.y, 6.1F * kUnit, kNear);
    EXPECT_NEAR(cap.transform.position.x, 1.0F, kNear);
}

TEST(InfraLook, ABufferStopFacesTheTrain) {
    const auto stop = mechapunk::BufferStopAt(vec3{0.0F}, vec3{1.0F, 0.0F, 0.0F}, kUnit);
    for (const InfraItem& item : stop) {
        EXPECT_NEAR(item.transform.rotationDegrees.y, 90.0F, kNear);  // Its +z toward +x.
    }
    EXPECT_TRUE(stop[1].glows);
}

TEST(InfraLook, TheCanopyStandsOverThePlatform) {
    // The platform out to +z from its edge: the canopy's +x turned that way,
    // so its y rotation is -90 degrees, and the benches on the platform.
    const vec3 edge{0.0F, 9.0F * kUnit, 0.0F};
    const vec3 out{0.0F, 0.0F, 1.0F};
    const std::vector<InfraItem> items = mechapunk::PlatformFurniture(edge, out, kUnit);
    const float yaw = glm::radians(Find(items, InfraPiece::Canopy).transform.rotationDegrees.y);
    EXPECT_NEAR(std::cos(yaw), out.x, kNear);
    EXPECT_NEAR(-std::sin(yaw), out.z, kNear);
    for (const InfraItem& item : items) {
        if (item.piece == InfraPiece::Bench) {
            EXPECT_NEAR(item.transform.position.z, 2.5F * kUnit, kNear);
            EXPECT_NEAR(item.transform.position.y, edge.y, kNear);
        }
    }
    EXPECT_TRUE(Find(items, InfraPiece::CanopyLights).glows);
}
