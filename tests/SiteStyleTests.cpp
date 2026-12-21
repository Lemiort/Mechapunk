// Task I, step I5: a site's building carries the style of the finished block
// from the night the site starts, the one StyleOf gives it.

#include <gtest/gtest.h>

#include <cstdint>

#include "mechapunk/sim/City.hpp"
#include "mechapunk/sim/GameTime.hpp"
#include "mechapunk/sim/World.hpp"

namespace sim = mechapunk::sim;

namespace {

[[nodiscard]] const sim::Building* Find(const sim::WorldState& state, sim::EntityId id) {
    for (const sim::Building& building : state.city.buildings) {
        if (building.id == id) {
            return &building;
        }
    }
    return nullptr;
}

}  // namespace

// REQ-041
TEST(SiteStyle, ARaisedBuildingHasTheStyleOfItsFinalHeight) {
    sim::World world = sim::World::Generate({.seed = 5, .robots = 1000});
    sim::EntityId home;
    std::uint32_t finalFloors = 0;
    for (int day = 0; day != 40 && !home.IsValid(); ++day) {
        world.RunFor(sim::kMinutesPerDay);
        for (const sim::Project& project : world.State().projects) {
            // A redevelopment's demolition (S7c) is no site going up; the
            // test asks the style of a building a Build project raises.
            if (project.kind != sim::ProjectKind::Build) {
                continue;
            }
            const sim::Building* building = Find(world.State(), project.building);
            ASSERT_TRUE(building != nullptr);
            home = project.building;
            finalFloors = building->floors + project.daysLeft;
            EXPECT_EQ(building->style, sim::StyleOf(building->kind, building->id, finalFloors))
                << "the site already knows what it will look like";
            break;
        }
    }
    ASSERT_TRUE(home.IsValid()) << "no site in 40 days";
    // The site ends and the building keeps that style at its final height:
    // the nights are run until the Build project ends. A redevelopment's
    // demolition (S7c) may stand on the finished block from that very night,
    // but its notice and the floors coming down run in later passes, so the
    // block still stands the night the site ends; what the rule makes of it
    // afterwards is no concern of this test.
    const auto stillGoing = [home](const sim::WorldState& state) {
        for (const sim::Project& project : state.projects) {
            if (project.building == home &&
                project.kind == sim::ProjectKind::Build) {
                return true;
            }
        }
        return false;
    };
    for (int guard = static_cast<int>(finalFloors) + 2;
         guard != 0 && stillGoing(world.State()); --guard) {
        world.RunFor(sim::kMinutesPerDay);
    }
    ASSERT_FALSE(stillGoing(world.State())) << "the site never ended";
    const sim::Building* done = Find(world.State(), home);
    ASSERT_TRUE(done != nullptr);
    EXPECT_EQ(done->floors, finalFloors);
    EXPECT_EQ(done->style, sim::StyleOf(done->kind, done->id, done->floors));
}
