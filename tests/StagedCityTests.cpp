// City-level rules on staged scenes (task Z, step Z6): what construction
// raises and when. Every test runs on seeds 1 to 10.

#include <gtest/gtest.h>

#include <algorithm>
#include <cstdint>

#include "Staged.hpp"
#include "mechapunk/sim/Construction.hpp"
#include "mechapunk/sim/World.hpp"

namespace sim = mechapunk::sim;

namespace {

// A town of four studio homes, \`tenants\` of them let, a dorm with beds to
// spare and a job for everyone, run for \`nights\` midnights.
sim::World TownOfStudios(std::uint64_t seed, int tenants, sim::Tick nights) {
    staged::Stage stage(seed);
    const sim::EntityId office = stage.Workspace(10);
    stage.Home(10, sim::ApartmentClass::Dorm);
    for (int home = 0; home != 4; ++home) {
        const sim::EntityId studio = stage.Home(1, sim::ApartmentClass::Studio);
        if (home < tenants) {
            stage.Robot({.home = studio, .job = office, .credits = 2000});
        }
    }
    sim::World world = stage.Build();
    world.RunFor((nights * sim::kMinutesPerDay) + 60);
    return world;
}

bool RaisedAHabitat(const sim::World& world) {
    return std::ranges::any_of(world.State().projects, [&](const sim::Project& project) {
        return project.reason == sim::ProjectReason::HomesShort;
    });
}

}  // namespace

// Half the market's homes stand empty, over the quarter the rule wants, so
// a fortnight raises nothing.
TEST(StagedCity, HomesNotShortRaisesNoHabitat) {
    staged::ForEachSeed(10, [](std::uint64_t seed) {
        const sim::World world = TownOfStudios(seed, 2, 14);
        EXPECT_FALSE(RaisedAHabitat(world));
        EXPECT_TRUE(world.State().projects.empty());
    });
}

// Every home let for \`construction.streakNights\` nights running: homes are
// short, and the housing trust starts a habitat the next midnight.
TEST(StagedCity, HomesShortForAStreakRaisesAHabitat) {
    staged::ForEachSeed(10, [](std::uint64_t seed) {
        const auto streak = sim::SimSettings{}.construction.streakNights;
        const sim::World world = TownOfStudios(seed, 4, static_cast<sim::Tick>(streak) + 1);
        EXPECT_TRUE(RaisedAHabitat(world));
    });
}
