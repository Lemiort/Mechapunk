// The metro below the square as the view draws it: where the ground is open, the
// walls round the track, who is seen, and the pavements robots keep to.
// REQ-315

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <vector>

#include <glm/geometric.hpp>

#include "CityMetroInternal.hpp"
#include "RouteWalks.hpp"
#include "Underground.hpp"
#include "mechapunk/sim/Centre.hpp"
#include "mechapunk/sim/Guideway.hpp"
#include "mechapunk/sim/World.hpp"

namespace sim = mechapunk::sim;
using namespace mechapunk;

namespace {

sim::City Generated(std::uint64_t seed, std::uint32_t grid) {
    sim::CityParams params{.gridSize = grid, .residents = 300};
    sim::Pcg32 random = sim::Pcg32::FromSeed(seed);
    sim::EntityIdAllocator ids;
    return sim::GenerateCity(params, random, ids);
}

bool InAny(const std::vector<GroundRect>& rects, float x, float z) {
    return std::ranges::any_of(rects, [&](const GroundRect& rect) { return rect.Holds(x, z); });
}

float AreaOf(const std::vector<GroundRect>& rects) {
    float area = 0.0F;
    for (const GroundRect& rect : rects) {
        area += rect.Area();
    }
    return area;
}

WalkPoint Street(float x, float z) {
    return {.position = glm::vec3{x * kS, kStreetHeight, z * kS}, .spread = 1.0F, .building = {}, .floor = 0};
}

}  // namespace

TEST(Underground, AHoleIsCutOnce) {
    const GroundRect whole{0.0F, 0.0F, 100.0F, 80.0F};
    const std::vector<GroundRect> holes{{10.0F, 10.0F, 30.0F, 20.0F}, {25.0F, 5.0F, 40.0F, 15.0F}, {90.0F, 70.0F, 120.0F, 90.0F}};
    const std::vector<GroundRect> parts = Without(whole, holes);
    for (float x = 0.5F; x < 100.0F; x += 1.0F) {
        for (float z = 0.5F; z < 80.0F; z += 1.0F) {
            const auto over = std::ranges::count_if(parts, [&](const GroundRect& part) { return part.Holds(x, z); });
            ASSERT_EQ(over, InAny(holes, x, z) ? 0 : 1) << x << " " << z;
        }
    }
    EXPECT_EQ(Without(whole, {}).size(), 1U);
}

// The ground is open wherever track passes through the street or just below it,
// closed over the tunnels, and no opening reaches a crossing.
TEST(Underground, TheGroundIsOpenWhereTheTrackPassesThroughIt) {
    for (const std::uint32_t grid : {5U, 7U, 9U}) {
        const sim::City city = Generated(grid, grid);
        const Underground below = UndergroundOf(city);
        ASSERT_FALSE(below.cuts.empty());
        int open = 0;
        int covered = 0;
        for (std::uint32_t index = 0; index < city.guideway.segments.size(); ++index) {
            const double length = city.guideway.segments[index].lengthMm;
            for (double mm = 0.0; mm <= length; mm += 1000.0) {
                const sim::TrackPose pose = sim::PoseAt(city.guideway, {.segment = index, .forward = true}, mm);
                const auto x = static_cast<float>(pose.x);
                const auto z = static_cast<float>(pose.z);
                if (pose.y > kCoveredMeters + 0.3 && pose.y < kOpenAboveMeters - 0.3) {
                    EXPECT_TRUE(InAny(below.cuts, x, z)) << x << " " << z << " at " << pose.y;
                    ++open;
                } else if (pose.y < kCoveredMeters - 0.3) {
                    EXPECT_FALSE(InAny(below.cuts, x, z)) << x << " " << z << " at " << pose.y;
                    ++covered;
                }
            }
        }
        EXPECT_GT(open, 0);
        EXPECT_GT(covered, 0);
        for (const GroundRect& cut : below.cuts) {
            for (const sim::CityNode& node : city.nodes) {
                const float x = std::clamp(static_cast<float>(node.x), cut.x0, cut.x1);
                const float z = std::clamp(static_cast<float>(node.z), cut.z0, cut.z1);
                EXPECT_TRUE(std::abs(x - static_cast<float>(node.x)) > 11.0F || std::abs(z - static_cast<float>(node.z)) > 11.0F)
                    << "an opening at crossing " << node.id.value;
            }
        }
        // The station's opening and the cuts lie apart, so no ground is cut twice.
        std::vector<GroundRect> all = below.cuts;
        all.insert(all.end(), below.station.begin(), below.station.end());
        const sim::CityNode& middle = city.nodes[city.centre->interchange.value];
        const auto x = static_cast<float>(middle.x);
        const auto z = static_cast<float>(middle.z);
        const GroundRect whole{x - 60.0F, z - 60.0F, x + 60.0F, z + 60.0F};
        std::vector<GroundRect> within;
        for (const GroundRect& hole : all) {
            const GroundRect part{std::max(hole.x0, whole.x0), std::max(hole.z0, whole.z0), std::min(hole.x1, whole.x1),
                                  std::min(hole.z1, whole.z1)};
            if (part.x0 < part.x1 && part.z0 < part.z1) {
                within.push_back(part);
            }
        }
        EXPECT_GE(within.size(), 5U);
        EXPECT_NEAR(AreaOf(within), AreaOf({whole}) - AreaOf(Without(whole, all)), 0.5F);
    }
}

// Track in the ground has a wall on both sides and a floor under it, and
// where it is covered a ceiling the trains pass under.
TEST(Underground, WallsFollowTheTrack) {
    const sim::City city = Generated(3, 8);
    const MetroPieces pieces = UndergroundPieces(city);
    const auto solidAt = [&](glm::vec3 meters) {
        const glm::vec3 p = meters * kS;
        return std::ranges::any_of(pieces.boxes, [&](const MetroBox& box) {
            return p.x >= box.minimum.x && p.x <= box.maximum.x && p.y >= box.minimum.y && p.y <= box.maximum.y &&
                   p.z >= box.minimum.z && p.z <= box.maximum.z;
        });
    };
    int checked = 0;
    for (std::uint32_t index = 0; index < city.guideway.segments.size(); ++index) {
        const sim::TrackSegment& segment = city.guideway.segments[index];
        if (segment.metersPerMinute == sim::kCurveMetersPerMinute) {
            continue;
        }
        for (double mm = 3000.0; mm < segment.lengthMm; mm += 3000.0) {
            const sim::TrackPose pose = sim::PoseAt(city.guideway, {.segment = index, .forward = true}, mm);
            if (pose.y > -0.5) {
                continue;
            }
            const glm::vec3 at{static_cast<float>(pose.x), static_cast<float>(pose.y), static_cast<float>(pose.z)};
            // Nothing stands where the train goes.
            for (const float up : {0.6F, 2.0F, 3.9F}) {
                for (const float aside : {-1.5F, 0.0F, 1.5F}) {
                    const bool alongX = std::abs(pose.dx) > std::abs(pose.dz);
                    const glm::vec3 body = at + glm::vec3{alongX ? 0.0F : aside, up, alongX ? aside : 0.0F};
                    EXPECT_FALSE(solidAt(body)) << body.x << " " << body.y << " " << body.z;
                }
            }
            const sim::CityNode& middle = city.nodes[city.centre->interchange.value];
            const bool alongX = std::abs(pose.dx) > std::abs(pose.dz);
            const float along = static_cast<float>(alongX ? pose.x - middle.x : pose.z - middle.z);
            if (std::abs(along) < 16.0F) {
                continue;  // The station's box.
            }
            const float line = static_cast<float>(alongX ? middle.z : middle.x);
            for (const float side : {-4.05F, 4.05F}) {
                EXPECT_TRUE(solidAt(alongX ? glm::vec3{at.x, at.y + 1.5F, line + side} : glm::vec3{line + side, at.y + 1.5F, at.z}))
                    << at.x << " " << at.y << " " << at.z;
            }
            EXPECT_TRUE(solidAt(at - glm::vec3{0.0F, 1.1F, 0.0F}) || pose.y > kOpenAboveMeters);
            ++checked;
        }
    }
    EXPECT_GT(checked, 100);
}

TEST(Underground, ThoseBelowAreSeenWhenTheStationIsOpenOrNearAnOpening) {
    const sim::City city = Generated(3, 8);
    const Underground below = UndergroundOf(city);
    const sim::CityNode& middle = city.nodes[city.centre->interchange.value];
    const glm::vec3 platform{static_cast<float>(middle.x) * kS, -7.0F * kS, static_cast<float>(middle.z + 5) * kS};
    EXPECT_FALSE(SeenBelow(below, platform, false));
    EXPECT_TRUE(SeenBelow(below, platform, true));
    EXPECT_TRUE(SeenBelow(below, platform + glm::vec3{0.0F, 7.1F * kS, 0.0F}, false));
    // Nobody on the platforms is, from end to end, but a train is where its
    // other end may stick out of the tunnel.
    for (std::uint32_t index = 0; index < city.guideway.platforms.size(); ++index) {
        const PlatformFrame frame = route_detail::PlatformFrameOf(city, index);
        for (float along = -13.0F; frame.middle.y < 0.0F && along <= 13.0F; along += 1.0F) {
            EXPECT_FALSE(SeenBelow(below, frame.middle + (frame.along * (along * kS)) + (frame.out * (3.0F * kS)), false)) << along;
        }
    }
    const GroundRect& mouth = *std::ranges::max_element(below.cuts, {}, &GroundRect::Area);
    const bool alongX = mouth.x1 - mouth.x0 > mouth.z1 - mouth.z0;
    const glm::vec3 inside = glm::vec3{alongX ? mouth.x1 + 8.0F : (mouth.x0 + mouth.x1) * 0.5F, -6.0F,
                                       alongX ? (mouth.z0 + mouth.z1) * 0.5F : mouth.z1 + 8.0F} * kS;
    EXPECT_FALSE(SeenBelow(below, inside, false));
    EXPECT_TRUE(SeenBelow(below, inside, false, 20.0F));
    const GroundRect& cut = below.cuts.front();
    EXPECT_TRUE(SeenBelow(below, glm::vec3{(cut.x0 + cut.x1) * 0.5F, -3.0F, (cut.z0 + cut.z1) * 0.5F} * kS, false));
}

// Through a block, out of a door in it, over its street, from its stairs and
// from one such block into another: never over an opening, ends where they were.
TEST(Underground, RobotsKeepToThePavementsPastTheRamps) {
    const sim::City city = Generated(3, 8);
    const Underground below = UndergroundOf(city);
    ASSERT_GE(below.blocks.size(), 5U);
    std::vector<std::vector<WalkPoint>> walks;
    for (const DugBlock& block : below.blocks) {
        const auto at = [&](float along, float across) {
            return block.alongX ? Street(along, block.line + across) : Street(block.line + across, along);
        };
        const float middle = (block.from + block.to) * 0.5F;
        walks.push_back({at(block.from, 0.0F), at(block.to, 0.0F)});
        walks.push_back({at(block.to, 0.0F), at(block.from, 0.0F)});
        // Doors on the pavement and of fronts that stand back from it.
        for (const float side : {-9.5F, 9.5F, -11.2F, 11.2F, -13.2F, 13.2F, -17.2F, 17.2F, -26.0F, 26.0F}) {
            walks.push_back({at(block.from + 45.0F, side), at(block.from, 0.0F)});
            walks.push_back({at(block.to, 0.0F), at(block.to - 45.0F, side)});
            walks.push_back({at(middle, side), at(block.from, 0.0F)});
            walks.push_back({at(block.to, 0.0F), at(middle - 20.0F, side)});
            walks.push_back({at(middle, side), at(middle + 15.0F, -side)});
            walks.push_back({at(middle, side), at(middle + 15.0F, side)});
        }
    }
    std::vector<glm::vec3> heads;
    for (std::uint32_t platform = 0; platform < city.guideway.platforms.size(); ++platform) {
        if (route_detail::PlatformFrameOf(city, platform).middle.y < 0.0F) {
            for (const float end : {-1.0F, 1.0F}) {
                heads.push_back(route_detail::StairsOf(city, platform, end).bottom);
            }
        }
    }
    ASSERT_EQ(heads.size(), 8U);
    const sim::CityNode& node = city.nodes[city.centre->interchange.value];
    for (const glm::vec3& a : heads) {
        const WalkPoint head{.position = a, .spread = 0.0F, .building = {}, .floor = 0};
        walks.push_back({head, Street(static_cast<float>(node.x), static_cast<float>(node.z))});
        walks.push_back({Street(static_cast<float>(node.x), static_cast<float>(node.z)), head});
        for (const glm::vec3& b : heads) {
            if (a != b) {
                walks.push_back({head, {.position = b, .spread = 0.0F, .building = {}, .floor = 0}});
            }
        }
    }
    for (std::vector<WalkPoint>& walk : walks) {
        const std::vector<WalkPoint> before = walk;
        KeepToPavements(below, walk);
        EXPECT_EQ(walk.front().position, before.front().position);
        EXPECT_EQ(walk.back().position, before.back().position);
        for (std::size_t index = 1; index < walk.size(); ++index) {
            const WalkPoint& a = walk[index - 1];
            const WalkPoint& b = walk[index];
            for (int step = 1; step < 200; ++step) {
                const float t = static_cast<float>(step) / 200.0F;
                const glm::vec3 meters = glm::mix(a.position, b.position, t) / kS;
                const float spread = glm::mix(a.spread, b.spread, t) * 1.45F;
                for (const float x : {-spread, 0.0F, spread}) {
                    for (const float z : {-spread, 0.0F, spread}) {
                        ASSERT_FALSE(InAny(below.cuts, meters.x + x, meters.z + z))
                            << "from " << before.front().position.x / kS << " " << before.front().position.z / kS << " to "
                            << before.back().position.x / kS << " " << before.back().position.z / kS << " at " << meters.x
                            << " " << meters.z;
                    }
                }
            }
        }
    }
    // Elsewhere nothing changes, nor on the way down.
    std::vector<WalkPoint> away{Street(0.0F, 0.0F), Street(100.0F, 0.0F)};
    KeepToPavements(below, away);
    EXPECT_EQ(away.size(), 2U);
}

// The stairs of a platform below lead up to the street, and its benches and
// edge lie on it.
TEST(Underground, StairsLeadUpToTheStreet) {
    const sim::City city = Generated(3, 8);
    int below = 0;
    for (std::uint32_t platform = 0; platform < city.guideway.platforms.size(); ++platform) {
        const PlatformFrame frame = route_detail::PlatformFrameOf(city, platform);
        if (frame.middle.y >= 0.0F) {
            continue;
        }
        ++below;
        for (const float end : {-1.0F, 1.0F}) {
            const Stairs stairs = StairsBeside(frame, end);
            EXPECT_FLOAT_EQ(stairs.bottom.y, kStreetHeight);
            EXPECT_FLOAT_EQ(stairs.top.y, frame.middle.y);
            EXPECT_GT(glm::dot(stairs.bottom - stairs.top, frame.along) * end, 0.0F) << "away from the platform";
        }
        EXPECT_FALSE(BelowPlatformPieces(frame).infra.empty());
    }
    EXPECT_EQ(below, 4);
}

// Without a line below the centre the ground is whole.
TEST(Underground, WithoutTrackNothingIsOpen) {
    const sim::World town = sim::World::Generate({.seed = 1, .robots = 30, .settings = sim::TownSettings()});
    EXPECT_TRUE(UndergroundOf(town.State().city).Empty());
    EXPECT_TRUE(UndergroundPieces(town.State().city).boxes.empty());
}
