// REQ-303
// The central square as it is drawn (CentreLook.hpp).

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <sstream>
#include <string>
#include <vector>

#include <glm/geometric.hpp>
#include <glm/trigonometric.hpp>

#include "CentreLook.hpp"
#include "ParkPlan.hpp"
#include "mechapunk/sim/Centre.hpp"
#include "mechapunk/sim/World.hpp"

using namespace mechapunk;

namespace {

constexpr float kHalfLot = static_cast<float>(sim::kSquareLotMeters) * 0.5F;

// How far a prop reaches from its middle, whichever way it is turned.
float ReachOf(PropKind kind) {
    switch (kind) {
        case PropKind::Tree: return 1.3F;
        case PropKind::Bench: return 0.85F;
        default: return 0.2F;  // A lamp's foot.
    }
}

std::vector<ParkProp> OfKind(PropKind kind) {
    std::vector<ParkProp> found;
    std::ranges::copy_if(ShapeOfSquare().props, std::back_inserter(found),
                         [&](const ParkProp& prop) { return prop.kind == kind; });
    return found;
}

// How far the monument's models reach from the middle, as they are exported.
float MonumentReach() {
    float reach = 0.0F;
    for (std::size_t piece = 0; piece < kCentrePieces; ++piece) {
        std::ifstream in(std::filesystem::path{MECHAPUNK_MODEL_DIR} / "centre" /
                         (std::string{CentrePieceName(static_cast<CentrePiece>(piece))} + ".obj"));
        for (std::string line; std::getline(in, line);) {
            std::istringstream words(line);
            std::string kind;
            float x = 0.0F;
            float y = 0.0F;
            float z = 0.0F;
            if (words >> kind && kind == "v" && words >> x >> y >> z) {
                reach = std::max({reach, std::abs(x), std::abs(z)});
            }
        }
    }
    return reach;
}

float Apart(glm::vec3 a, glm::vec3 b) { return std::hypot(a.x - b.x, a.z - b.z); }

}  // namespace

TEST(CentreLook, EverythingLiesInsideTheLot) {
    const SquareShape& square = ShapeOfSquare();
    ASSERT_GT(square.slabs.size(), 1U);
    // The first slab paves the lot and the margin round it, up to the pavements.
    EXPECT_EQ(square.slabs.front().size.x, static_cast<float>(sim::kSquareLotMeters + (2 * sim::kLotMarginMeters)));
    for (std::size_t slab = 1; slab < square.slabs.size(); ++slab) {
        EXPECT_LE(std::abs(square.slabs[slab].middle.x) + (square.slabs[slab].size.x * 0.5F), kHalfLot) << slab;
        EXPECT_LE(std::abs(square.slabs[slab].middle.z) + (square.slabs[slab].size.z * 0.5F), kHalfLot) << slab;
    }
    for (const ParkProp& prop : square.props) {
        EXPECT_LE(std::abs(prop.offset.x) + ReachOf(prop.kind), kHalfLot);
        EXPECT_LE(std::abs(prop.offset.z) + ReachOf(prop.kind), kHalfLot);
    }
}

TEST(CentreLook, EverythingStandsOnTheHighestPavingUnderIt) {
    const SquareShape& square = ShapeOfSquare();
    const auto top = [&](glm::vec3 at) {
        float highest = 0.0F;
        for (const SquareSlab& slab : square.slabs) {
            if (std::abs(at.x - slab.middle.x) <= slab.size.x * 0.5F &&
                std::abs(at.z - slab.middle.z) <= slab.size.z * 0.5F) {
                highest = std::max(highest, slab.size.y);
            }
        }
        return highest;
    };
    for (const ParkProp& prop : square.props) {
        EXPECT_GT(prop.offset.y, 0.0F);
        EXPECT_EQ(prop.offset.y, top(prop.offset));
    }
    for (const SquareSeat& seat : SquareSeats()) {
        EXPECT_EQ(seat.position.y, top(seat.position));
    }
}

TEST(CentreLook, NothingStandsOnAnotherOrInTheWay) {
    const float monument = MonumentReach();
    ASSERT_GT(monument, 1.0F);
    EXPECT_LT(monument, kHalfLot);
    EXPECT_GT(Apart(kPerformerSpot, {}), monument + kPerformerRoomMeters);
    const std::vector<ParkProp>& props = ShapeOfSquare().props;
    for (std::size_t one = 0; one < props.size(); ++one) {
        const float reach = ReachOf(props[one].kind);
        for (std::size_t two = one + 1; two < props.size(); ++two) {
            EXPECT_GT(Apart(props[one].offset, props[two].offset), reach + ReachOf(props[two].kind))
                << one << " and " << two;
        }
        EXPECT_GT(std::max(std::abs(props[one].offset.x), std::abs(props[one].offset.z)), monument + reach) << one;
        EXPECT_GT(Apart(props[one].offset, kPerformerSpot), kPerformerRoomMeters + reach) << one;
        EXPECT_FALSE(props[one].offset.x - reach < kMetroExitX && props[one].offset.z + reach > kMetroExitZ) << one;
    }
    // Only trees stand in the beds.
    for (const SquareSlab& slab : ShapeOfSquare().slabs) {
        if (slab.pattern != Pattern::Concrete) {
            continue;
        }
        EXPECT_FALSE(slab.middle.x - (slab.size.x * 0.5F) < kMetroExitX &&
                     slab.middle.z + (slab.size.z * 0.5F) > kMetroExitZ);
        for (const ParkProp& prop : props) {
            const bool inside =
                std::abs(prop.offset.x - slab.middle.x) < (slab.size.x * 0.5F) + 0.3F &&
                std::abs(prop.offset.z - slab.middle.z) < (slab.size.z * 0.5F) + 0.3F;
            EXPECT_TRUE(!inside || prop.kind == PropKind::Tree);
        }
    }
}

TEST(CentreLook, EveryBenchHasTwoSeats) {
    const std::vector<ParkProp> benches = OfKind(PropKind::Bench);
    ASSERT_EQ(benches.size(), 20U);
    const std::vector<SquareSeat>& seats = SquareSeats();
    ASSERT_EQ(seats.size(), benches.size() * 2);
    for (std::size_t seat = 0; seat < seats.size(); ++seat) {
        const ParkProp& bench = benches[seat / 2];
        EXPECT_NEAR(Apart(seats[seat].position, bench.offset), 0.4F, 1e-4F);
        EXPECT_EQ(seats[seat].yawDegrees, bench.yawDegrees);
        // Along the bench, not before or behind it.
        const float yaw = glm::radians(bench.yawDegrees);
        const glm::vec3 looks{std::sin(yaw), 0.0F, std::cos(yaw)};
        EXPECT_NEAR(glm::dot(seats[seat].position - bench.offset, looks), 0.0F, 1e-4F);
    }
}

TEST(CentreLook, TheMonumentsModelsAreExported) {
    for (std::size_t piece = 0; piece < kCentrePieces; ++piece) {
        const std::string name = CentrePieceName(static_cast<CentrePiece>(piece));
        EXPECT_TRUE(std::filesystem::exists(std::filesystem::path{MECHAPUNK_MODEL_DIR} / "centre" / (name + ".obj")))
            << name << ": run python scripts/export_forma.py";
    }
    EXPECT_EQ(MonumentDraws().size(), 2U);
}

// The parks keep off the square and the other land of the centre.
TEST(CentreLook, NoParkStandsOnTheCentresLand) {
    const sim::World world = sim::World::Generate({.seed = 1, .robots = 1000});
    const sim::City& city = world.State().city;
    ASSERT_TRUE(city.centre.has_value());
    ParkPlan plan;
    std::size_t parks = 0;
    for (const ParkPlan::Square& square : plan.Update(city)) {
        for (const ParkLot& park : plan.In(square)) {
            ++parks;
            for (const sim::LandRect& kept : sim::CentreLand(city)) {
                EXPECT_FALSE(sim::Overlaps(park.lot, kept));
            }
        }
    }
    EXPECT_GT(parks, 0U);
}
