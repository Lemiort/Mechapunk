// The homes tests of task D (construction), split off `ConstructionTests.cpp`
// to make room (task S6, step S6a): `World::ReviewConstruction`
// (sim/src/Construction.cpp) raises a habitat when the market's homes have
// stood under a quarter empty for seven nights, and leaves one alone when
// they have not. The raise, plot and validation tests stay in
// `ConstructionTests.cpp`; the helpers the two files share - `RunUntilSiteOf`,
// `ProjectBuilding` and `BuildingWithId` - are restated here the way
// `ReadText` is in both fixture test files, so each file stands alone.

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>

#include "mechapunk/sim/City.hpp"
#include "mechapunk/sim/Construction.hpp"
#include "mechapunk/sim/Economy.hpp"
#include "mechapunk/sim/GameTime.hpp"
#include "mechapunk/sim/World.hpp"

namespace sim = mechapunk::sim;

namespace {

// The share `ReviewConstruction` measures (Construction.cpp), restated here so
// a test says which number it is about: a quarter of the market's homes
// standing empty is room enough.
constexpr std::int64_t kMarketVacancyPercent = 25;

// The market's homes of a city: the apartments of the classes `SetPrices`
// counts, `ApartmentClass::Studio` up; a government dorm bed is off the market.
[[nodiscard]] std::int64_t MarketHomes(const sim::WorldState& state) {
    std::int64_t homes = 0;
    for (const sim::Building& building : state.city.buildings) {
        for (const sim::Room& room : building.rooms) {
            if (room.kind == sim::RoomKind::Apartment &&
                static_cast<std::size_t>(room.apartmentClass) >= 2) {
                ++homes;
            }
        }
    }
    return homes;
}

// The robots who want a market home on a saved day: those living in one and
// those in dorm beds (`residentsByClass[0]`), who all want out.
[[nodiscard]] std::int64_t MarketResidents(const sim::DailyStats& stats) {
    std::int64_t lived = 0;
    for (std::size_t index = 0; index != stats.residentsByClass.size(); ++index) {
        lived += stats.residentsByClass.at(index);
    }
    return lived;
}

// Per cent of the market's homes standing empty on a saved day, measured as
// `ReviewConstruction` measures it: the homes the city has now, the robots
// that day lived in them.
[[nodiscard]] std::int64_t MarketVacancyPercent(const sim::WorldState& state,
                                                const sim::DailyStats& stats) {
    const std::int64_t homes = MarketHomes(state);
    const std::int64_t lived = MarketResidents(stats);
    const std::int64_t vacant = homes > lived ? homes - lived : 0;
    return homes > 0 ? vacant * 100 / homes : 0;
}

// The economy's organization with this id.
[[nodiscard]] const sim::Organization* OrganizationWithId(
    const sim::WorldState& state, sim::EntityId id) {
    for (const sim::Organization& organization : state.economy.organizations) {
        if (organization.id == id) {
            return &organization;
        }
    }
    return nullptr;
}

// The city's building with this id.
[[nodiscard]] const sim::Building* BuildingWithId(const sim::WorldState& state,
                                                  sim::EntityId id) {
    for (const sim::Building& building : state.city.buildings) {
        if (building.id == id) {
            return &building;
        }
    }
    return nullptr;
}

// The building a project is raising.
[[nodiscard]] const sim::Building* ProjectBuilding(
    const sim::WorldState& state, const sim::Project& project) {
    return BuildingWithId(state, project.building);
}

// Runs the city a night at a time until a site of `kind` is going up, and says
// whether one ever started: the shortage is read off seven saved days, so a
// site starts only after the seventh night of it. Returns the project, or
// null; the pointer is only good until the city changes again.
[[nodiscard]] const sim::Project* RunUntilSiteOf(sim::World& world, sim::Tick days,
                                                 sim::BuildingKind kind) {
    for (sim::Tick day = 0; day != days; ++day) {
        world.RunFor(sim::kMinutesPerDay);
        const sim::WorldState& state = world.State();
        for (const sim::Project& project : state.projects) {
            const sim::Building* building = ProjectBuilding(state, project);
            // Only a Build project is a site going up: a redevelopment's
            // demolition (S7c) targets a building too, and is no site.
            if (building != nullptr && building->kind == kind &&
                project.kind == sim::ProjectKind::Build) {
                return &project;
            }
        }
    }
    return nullptr;
}

// The project raising a workplace.
[[nodiscard]] const sim::Project* WorkplaceSite(const sim::WorldState& state) {
    for (const sim::Project& project : state.projects) {
        const sim::Building* building = ProjectBuilding(state, project);
        if (building != nullptr && building->kind == sim::BuildingKind::Workplace) {
            return &project;
        }
    }
    return nullptr;
}

}  // namespace

// REQ-027
TEST(Construction, HomesShortRaisesAHabitat) {
    // A young city's dorm lodgers all want a market home: with them counted,
    // fewer than a quarter of the market's homes stand free for them seven
    // nights running, so the review raises a habitat.
    sim::World world = sim::World::Generate({.seed = 5, .robots = 1000});
    const sim::Project* site = RunUntilSiteOf(world, 40, sim::BuildingKind::Habitat);
    ASSERT_TRUE(site != nullptr) << "no habitat site in 40 days";
    const sim::WorldState& state = world.State();
    const sim::Building* building = ProjectBuilding(state, *site);
    ASSERT_TRUE(building != nullptr);
    EXPECT_EQ(building->kind, sim::BuildingKind::Habitat);
    EXPECT_EQ(site->daysLeft, 6U) << "six floors above the ground floor";
    EXPECT_EQ(site->floorsDone, 1U) << "the ground floor stands from the first night";
    EXPECT_EQ(site->reason, sim::ProjectReason::HomesShort)
        << "the market's homes ran short for seven nights";
    EXPECT_EQ(building->floors, 1U);
    // The ground floor is the site office, and nothing else (step D3b).
    ASSERT_EQ(building->rooms.size(), 1U) << "the site office is the ground floor";
    EXPECT_EQ(building->rooms.front().kind, sim::RoomKind::SiteOffice);

    // The home is owned by the housing trust, the homes nobody else owns.
    const sim::Organization* owner = OrganizationWithId(state, site->owner);
    ASSERT_TRUE(owner != nullptr);
    EXPECT_EQ(owner->sector, sim::Sector::Housing);

    // The seven nights the rule looked at are all under the share.
    ASSERT_GE(state.history.size(), 7U);
    for (std::size_t day = state.history.size() - 7; day != state.history.size(); ++day) {
        EXPECT_LT(MarketVacancyPercent(state, state.history[day]), kMarketVacancyPercent)
            << "day " << state.history[day].day;
    }
    EXPECT_TRUE(WorkplaceSite(state) == nullptr) << "jobs are not short in this city";
}

// A new habitat site rises at least as high as its land holds: in a city of
// 5000 robots the middle's least is well over `habitatFloors` (6), and the
// first site the nightly review raises there is planned to reach it, ground
// floor counted, so the owner's rule finds nothing to rebuild once it stands.
TEST(Construction, ANewHabitatRisesAsHighAsItsLandHolds) {
    sim::SimSettings eager;
    ASSERT_TRUE(sim::ApplySetting(eager, "construction.streakNights", 1));
    ASSERT_TRUE(sim::ApplySetting(eager, "construction.marketVacancyPercent", 100));
    sim::World world = sim::World::Generate({.seed = 5, .robots = 5000, .settings = eager});
    const std::uint32_t habitatFloors = static_cast<std::uint32_t>(eager.construction.habitatFloors);
    for (int night = 0; night != 5 && world.State().projects.empty(); ++night) {
        world.RunFor(sim::kMinutesPerDay);
    }
    const sim::WorldState& state = world.State();
    const auto site = std::ranges::find_if(state.projects, [&](const sim::Project& project) {
        const sim::Building* building = BuildingWithId(state, project.building);
        return project.kind == sim::ProjectKind::Build && building != nullptr &&
               building->kind == sim::BuildingKind::Habitat;
    });
    ASSERT_NE(site, state.projects.end()) << "homes short every night: a habitat site starts";
    const sim::Building* building = BuildingWithId(state, site->building);
    // The height it will reach: the floors standing and the nights to come.
    const std::uint32_t reach = building->floors + site->daysLeft;
    EXPECT_GT(reach, habitatFloors + 1) << "the middle of a big city holds more than the least a site builds";
    // The owner's rule reads the same least: the finished block is not
    // lower than it (it would come down the night it stands).
    const sim::Building& finished = *building;
    // How much a city of this many robots rises in the middle and the low
    // end of generation's draw there (City.cpp's `Urbanity` and `Lerp`).
    const double urbanity =
        std::clamp((static_cast<double>(state.robots.size()) - 500.0) / (6000.0 - 500.0), 0.0, 1.0);
    const double centrality = sim::CentralityOf(state.city, finished.entrance) * urbanity;
    const auto edge = static_cast<std::uint32_t>(state.settings.city.minFloors);
    const auto central = static_cast<std::uint32_t>(state.settings.city.minCentralFloors);
    const std::uint32_t least =
        edge + static_cast<std::uint32_t>(std::lround(static_cast<double>(central - edge) * centrality));
    EXPECT_GE(reach, least + 1) << building->name;
}
