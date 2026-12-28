// REQ-311
// Where the square's visitors sit and stand, and how they walk there
// (SquareSpots.hpp).

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

#include <glm/geometric.hpp>
#include <glm/trigonometric.hpp>

#include "CentreLook.hpp"
#include "SquareSpots.hpp"
#include "mechapunk/sim/Centre.hpp"

using namespace mechapunk;

namespace {

float Apart(glm::vec3 a, glm::vec3 b) { return std::hypot(a.x - b.x, a.z - b.z); }

// Whether a point is in a bed, a bench, a lamp's foot or the monument,
// `room` meters wider each way.
bool Inside(glm::vec3 at, float room) {
    if (std::max(std::abs(at.x), std::abs(at.z)) < 4.5F + room) {
        return true;
    }
    for (const SquareSlab& slab : ShapeOfSquare().slabs) {
        if (slab.size.y > 0.3F && std::abs(at.x - slab.middle.x) < (slab.size.x * 0.5F) + room &&
            std::abs(at.z - slab.middle.z) < (slab.size.z * 0.5F) + room) {
            return true;
        }
    }
    return std::ranges::any_of(ShapeOfSquare().props, [&](const ParkProp& prop) {
        if (prop.kind == PropKind::StreetLamp) {
            return Apart(at, prop.offset) < 0.15F + room;
        }
        if (prop.kind != PropKind::Bench) {
            return false;
        }
        const float yaw = glm::radians(prop.yawDegrees);
        const glm::vec3 off = at - prop.offset;
        const float along = (off.x * std::cos(yaw)) - (off.z * std::sin(yaw));
        const float out = (off.x * std::sin(yaw)) + (off.z * std::cos(yaw));
        return std::abs(along) < 0.8F + room && std::abs(out) < 0.25F + room;
    });
}

}  // namespace

TEST(SquareSpots, EverybodyTheSquareHoldsHasAPlace) {
    const std::vector<SquareSpot>& spots = SquareSpots();
    ASSERT_EQ(spots.size(), sim::kSquarePlaces);
    EXPECT_EQ(static_cast<std::size_t>(std::ranges::count(spots, true, &SquareSpot::seated)), SquareSeatCount());
    for (std::size_t one = 0; one < spots.size(); ++one) {
        EXPECT_LT(std::max(std::abs(spots[one].position.x), std::abs(spots[one].position.z)), 55.0F) << one;
        for (std::size_t other = one + 1; other < spots.size(); ++other) {
            EXPECT_GT(Apart(spots[one].position, spots[other].position), 0.7F) << one << " and " << other;
        }
        if (spots[one].seated) {
            continue;
        }
        EXPECT_FALSE(Inside(spots[one].position, 0.3F)) << one;
        EXPECT_GT(Apart(spots[one].position, kPerformerSpot), kPerformerRoomMeters) << one;
        EXPECT_FALSE(spots[one].position.x < kMetroExitX && spots[one].position.z > kMetroExitZ) << one;
    }
}

TEST(SquareSpots, ThoseInAGroupLookAtEachOther) {
    const std::vector<SquareSpot>& spots = SquareSpots();
    ASSERT_EQ((spots.size() - SquareSeatCount()) % kTalkers, 0U);
    for (std::size_t first = SquareSeatCount(); first < spots.size(); first += kTalkers) {
        for (std::size_t one = first; one < first + kTalkers; ++one) {
            const float yaw = glm::radians(spots[one].yawDegrees);
            const glm::vec3 looks{std::sin(yaw), 0.0F, std::cos(yaw)};
            for (std::size_t other = first; other < first + kTalkers; ++other) {
                if (one != other) {
                    EXPECT_LT(Apart(spots[one].position, spots[other].position), 2.0F);
                    EXPECT_GT(glm::dot(looks, spots[other].position - spots[one].position), 0.0F) << one << " and " << other;
                }
            }
        }
    }
}

TEST(SquareSpots, TheWaysGoRoundWhateverStandsThere) {
    for (const SquareCorner corner : {SquareCorner::SouthWest, SquareCorner::SouthEast}) {
        for (std::size_t spot = 0; spot < SquareSpots().size(); ++spot) {
            const std::vector<glm::vec3> way = SquareWay(spot, corner);
            ASSERT_GE(way.size(), 2U);
            EXPECT_EQ(way.front(), SquareSpots()[spot].position);
            EXPECT_LT(Apart(way.back(), CornerPoint(corner)), 1e-3F);
            float length = 0.0F;
            // From a bench the first step is out of the seat.
            for (std::size_t leg = SquareSpots()[spot].seated ? 2 : 1; leg < way.size(); ++leg) {
                const float step = Apart(way[leg - 1], way[leg]);
                length += step;
                for (float at = 0.0F; at <= step; at += 0.1F) {
                    const glm::vec3 point = glm::mix(way[leg - 1], way[leg], step > 0.0F ? at / step : 0.0F);
                    ASSERT_FALSE(Inside(point, 0.2F)) << spot << " at " << point.x << ", " << point.z;
                }
            }
            // No long way round.
            EXPECT_LT(length, (Apart(way.front(), way.back()) * 1.35F) + 3.0F) << spot;
        }
    }
}

TEST(SquareSpots, VisitorsLookForCompanyAndNobodySharesAPlace) {
    std::vector<bool> taken(SquareSpots().size(), false);
    std::size_t alone = 0;
    for (std::uint64_t robot = 1; robot <= SquareSpots().size(); ++robot) {
        const std::size_t spot = PickSquareSpot(robot * 7, taken);
        ASSERT_LT(spot, taken.size());
        ASSERT_FALSE(taken[spot]) << robot;
        EXPECT_EQ(spot, PickSquareSpot(robot * 7, taken));
        taken[spot] = true;
        if (robot == 30) {
            std::size_t standing = 0;
            for (std::size_t first = SquareSeatCount(); first < taken.size(); first += kTalkers) {
                const auto members = std::count(taken.begin() + static_cast<std::ptrdiff_t>(first), taken.begin() + static_cast<std::ptrdiff_t>(first + kTalkers), true);
                standing += static_cast<std::size_t>(members);
                alone += members == 1 ? 1U : 0U;
            }
            // Some sit and some stand, and few stand by themselves.
            EXPECT_GT(standing, 8U);
            EXPECT_LT(standing, 28U);
            EXPECT_LT(alone * 3, standing);
        }
    }
    EXPECT_FALSE(std::ranges::contains(taken, false));
}
