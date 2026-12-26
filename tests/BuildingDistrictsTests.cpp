// REQ-289
// Which buildings are simple, and when their districts are made again
// (BuildingDistricts.hpp).

#include <gtest/gtest.h>

#include <map>
#include <vector>

#include "BuildingDistricts.hpp"

using namespace mechapunk;

namespace {

using Square = DistrictPlan::Square;
constexpr double kBudget = 2.0;

struct Drawn {
    DistrictPlan plan{10.0F};
    std::map<Square, std::vector<std::uint64_t>> districts;
    std::vector<Square> order;
    double cost{1.5};

    DistrictPlan::Work Update(glm::vec3 eye = {}, bool everything = false) {
        order.clear();
        return plan.Update(eye, everything, kBudget, [this](Square square, const DistrictPlan::Buildings& buildings) {
            order.push_back(square);
            districts[square].assign(buildings.begin(), buildings.end());
            return cost;
        });
    }
};

}  // namespace

TEST(BuildingDistricts, ABuildingIsInTheDistrictOfItsMiddle) {
    const DistrictPlan plan(10.0F);
    EXPECT_EQ(plan.SquareOf({0.0F, 5.0F, 9.9F}), (Square{0, 0}));
    EXPECT_EQ(plan.SquareOf({10.0F, 0.0F, -0.1F}), (Square{1, -1}));
}

TEST(BuildingDistricts, BuildingsAreInIdOrder) {
    Drawn drawn;
    for (const std::uint64_t id : {9U, 2U, 5U}) {
        drawn.plan.Add(id, {1.0F, 0.0F, 1.0F});
        drawn.plan.Want(id, true, false);
    }
    drawn.Update();
    EXPECT_EQ((drawn.districts[{0, 0}]), (std::vector<std::uint64_t>{2, 5, 9}));
}

TEST(BuildingDistricts, OnlyTheChangedDistrictIsMadeAgain) {
    Drawn drawn;
    drawn.plan.Add(1, {1.0F, 0.0F, 1.0F});
    drawn.plan.Add(2, {11.0F, 0.0F, 1.0F});
    drawn.plan.Want(1, true, false);
    drawn.plan.Want(2, true, false);
    EXPECT_EQ(drawn.Update({}, true).districts, 2U);
    EXPECT_EQ(drawn.Update().districts, 0U);
    drawn.plan.Want(2, false, false);
    drawn.Update();
    EXPECT_EQ(drawn.order, (std::vector<Square>{{1, 0}}));
    EXPECT_TRUE(drawn.plan.IsSimple(1));
    EXPECT_FALSE(drawn.plan.IsSimple(2));
}

TEST(BuildingDistricts, LevelsKeepToTheBudgetNearestFirst) {
    Drawn drawn;
    for (std::uint64_t id = 0; id < 4; ++id) {
        drawn.plan.Add(id, {(static_cast<float>(id) * 10.0F) + 1.0F, 0.0F, 1.0F});
        drawn.plan.Want(id, true, false);
    }
    // What a district costs is known only once it was made.
    drawn.Update({}, true);
    for (std::uint64_t id = 0; id < 4; ++id) {
        drawn.plan.Want(id, false, false);
    }
    const glm::vec3 eye{35.0F, 0.0F, 1.0F};
    for (const int column : {3, 2, 1, 0}) {
        EXPECT_LE(drawn.Update(eye).milliseconds, kBudget);
        EXPECT_EQ(drawn.order, (std::vector<Square>{{column, 0}}));
        for (std::uint64_t id = 0; id < 4; ++id) {
            // Those that wait keep their old look.
            EXPECT_EQ(drawn.plan.IsSimple(id), static_cast<int>(id) < column);
        }
    }
    EXPECT_EQ(drawn.Update(eye).districts, 0U);
}

TEST(BuildingDistricts, ChangesToBuildingsNeverWait) {
    Drawn drawn;
    for (std::uint64_t id = 0; id < 4; ++id) {
        drawn.plan.Add(id, {(static_cast<float>(id) * 10.0F) + 1.0F, 0.0F, 1.0F});
        drawn.plan.Want(id, true, false);
    }
    drawn.Update({}, true);
    drawn.cost = 5.0;
    drawn.plan.Remove(0);
    drawn.plan.Remove(1);
    drawn.plan.Add(1, {11.0F, 0.0F, 1.0F});
    drawn.plan.Want(2, false, true);   // Opened.
    drawn.plan.Want(3, false, false);  // Nearer the camera.
    drawn.Update({35.0F, 0.0F, 1.0F});
    EXPECT_EQ(drawn.order, (std::vector<Square>{{0, 0}, {1, 0}, {2, 0}}));
    EXPECT_TRUE(drawn.districts.at({0, 0}).empty());
    EXPECT_FALSE(drawn.plan.Has(0));
    EXPECT_FALSE(drawn.plan.IsSimple(1));
    EXPECT_FALSE(drawn.plan.IsSimple(2));
    EXPECT_TRUE(drawn.plan.IsSimple(3));
}

TEST(BuildingDistricts, AJumpMakesEverythingAtOnce) {
    Drawn drawn;
    drawn.cost = 100.0;
    for (std::uint64_t id = 0; id < 20; ++id) {
        drawn.plan.Add(id, {(static_cast<float>(id) * 10.0F) + 1.0F, 0.0F, 1.0F});
        drawn.plan.Want(id, true, false);
    }
    EXPECT_EQ(drawn.Update({}, true).districts, 20U);
    EXPECT_EQ(drawn.Update().districts, 0U);
}

TEST(BuildingDistricts, ABuildingThatComesBackInTimeChangesNothing) {
    Drawn drawn;
    drawn.plan.Add(1, {});
    drawn.plan.Want(1, true, false);
    drawn.plan.Want(1, false, false);
    EXPECT_EQ(drawn.Update({}, true).districts, 0U);
}
