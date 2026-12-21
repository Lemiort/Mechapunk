// Tests for what a site pays: `World::ReviewConstruction` (sim/src/Construction.cpp)
// charges a going-up site the supplies it costs every night through
// `PaySupplies` (Money.cpp), counts into the project the credits its owner
// was charged night by night, and names the shortage that started it (task D,
// step D5b2). The review's other business - the two shortages that start a
// site, its floors, its plot and its validity - stays in
// `tests/ConstructionTests.cpp`, split by topic as D3d split the site office
// tests out of that file.

#include <gtest/gtest.h>

#include <cstdint>

#include "mechapunk/sim/City.hpp"
#include "mechapunk/sim/Construction.hpp"
#include "mechapunk/sim/Economy.hpp"
#include "mechapunk/sim/GameTime.hpp"
#include "mechapunk/sim/World.hpp"

namespace sim = mechapunk::sim;

namespace {

// The economy's organization of a sector, in the order `Economy` keeps them.
[[nodiscard]] const sim::Organization* SectorOrganization(
    const sim::WorldState& state, sim::Sector sector) {
    for (const sim::Organization& organization : state.economy.organizations) {
        if (organization.sector == sector) {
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

// The Build project raising a habitat, if the city has one: the workplace
// sites start on the same night, so the first project is not always a home,
// and a redevelopment's demolition (S7c) targets a habitat too.
[[nodiscard]] const sim::Project* HabitatSite(const sim::WorldState& state) {
    for (const sim::Project& project : state.projects) {
        const sim::Building* building = ProjectBuilding(state, project);
        if (building != nullptr && building->kind == sim::BuildingKind::Habitat &&
            project.kind == sim::ProjectKind::Build) {
            return &project;
        }
    }
    return nullptr;
}

// The world with money moved from City Hall's treasury to the housing trust,
// so the money of the city is what it was: a generated trust spends what it
// has on its first nights, and these scenes are about what a site pays.
[[nodiscard]] sim::World FundTheTrust(const sim::World& world) {
    sim::WorldState state = world.State();
    sim::Organization* hall = nullptr;
    sim::Organization* trust = nullptr;
    for (sim::Organization& organization : state.economy.organizations) {
        if (organization.sector == sim::Sector::Government && hall == nullptr) {
            hall = &organization;
        }
        if (organization.sector == sim::Sector::Housing && trust == nullptr) {
            trust = &organization;
        }
    }
    constexpr std::int64_t kFunds = 2000;
    EXPECT_GE(hall->credits, kFunds);
    hall->credits -= kFunds;
    trust->credits += kFunds;
    auto funded = sim::World::FromState(std::move(state));
    EXPECT_TRUE(funded.has_value()) << funded.error();
    return std::move(*funded);
}

}  // namespace

// REQ-028
TEST(SiteSupplies, TheOwnerPaysTheSuppliesTheSiteCosts) {
    sim::World started = sim::World::Generate({.seed = 5, .robots = 1000});
    ASSERT_TRUE(RunUntilSiteOf(started, 40, sim::BuildingKind::Habitat) != nullptr);
    sim::World world = FundTheTrust(started);
    // One night more, so the site has paid its supplies and raised a floor.
    world.RunFor(sim::kMinutesPerDay);

    const sim::WorldState& state = world.State();
    // Only a site that was already going up pays tonight: the review advances
    // the sites first and starts new ones after, so a site started this very
    // midnight has not paid yet. `floorsDone` above the ground floor says it
    // has raised a floor, so it was there to pay.
    int sitesPaying = 0;
    for (const sim::Project& project : state.projects) {
        const sim::Building* building = ProjectBuilding(state, project);
        if (building != nullptr && building->kind == sim::BuildingKind::Habitat &&
            project.kind == sim::ProjectKind::Build && project.floorsDone > 1) {
            ++sitesPaying;
        }
    }
    ASSERT_GT(sitesPaying, 0);

    const sim::Organization* trust = SectorOrganization(state, sim::Sector::Housing);
    const sim::Organization* industry = SectorOrganization(state, sim::Sector::Industry);
    ASSERT_TRUE(trust != nullptr);
    ASSERT_TRUE(industry != nullptr);

    // A redevelopment's demolition (S7c) asks `demolitionCostNight` a night
    // through the same `PaySupplies`, and its owner is the target habitat's -
    // the housing trust, the generated homes' owner - so the trust's share of
    // it lands in the trust's book beside the sites'. Only a demolition that
    // was already going up pays tonight, as with the sites: one this very
    // midnight's review pushed has paid nothing yet - `costSoFar` above zero
    // says it was there to pay.
    int demolitionsPaying = 0;
    for (const sim::Project& project : state.projects) {
        if (project.kind == sim::ProjectKind::Demolish &&
            project.owner == trust->id && project.costSoFar > 0) {
            ++demolitionsPaying;
        }
    }

    // The books rolled over before the review, so tonight's supplies are
    // only what the sites and the demolitions paid: the housing trust's
    // sector share of the night's ask, and nothing for an industry
    // corporation, whose supplies are what the other sectors buy from it
    // (PaySupplies, Money.cpp).
    EXPECT_EQ(trust->today.supplies, 100 * (sitesPaying + demolitionsPaying));
    EXPECT_EQ(industry->today.supplies, 0) << "no workplace is going up here";

    // Money still adds up, with the supply market taking the site's share.
    EXPECT_TRUE(sim::ValidateEconomy(state).has_value())
        << sim::ValidateEconomy(state).error();
}

// A site that has run a few nights counts what it paid and says why it was
// raised: the cost is the credits its owner was charged night by night - the
// housing trust's half of the 200 a site asks for (PaySupplies, Money.cpp) -
// and the reason is the shortage the review read off the saved history.
// REQ-032
TEST(SiteSupplies, SiteCountsItsCostAndNamesItsReason) {
    sim::World started = sim::World::Generate({.seed = 5, .robots = 1000});
    const sim::Project* site = RunUntilSiteOf(started, 40, sim::BuildingKind::Habitat);
    ASSERT_TRUE(site != nullptr) << "no habitat site in 40 days";
    // The review advances the sites going up and starts new ones after, so
    // the site raised this very midnight has paid nothing yet.
    EXPECT_EQ(site->costSoFar, 0);
    EXPECT_EQ(site->reason, sim::ProjectReason::HomesShort);
    sim::World world = FundTheTrust(started);

    world.RunFor(sim::kMinutesPerDay);
    const sim::Project* going = HabitatSite(world.State());
    ASSERT_TRUE(going != nullptr) << "the site is still going up";
    EXPECT_EQ(going->costSoFar, 100) << "the trust's half of the site's 200";
    EXPECT_EQ(going->reason, sim::ProjectReason::HomesShort);

    world.RunFor(sim::kMinutesPerDay);
    going = HabitatSite(world.State());
    ASSERT_TRUE(going != nullptr) << "six floors to raise";
    EXPECT_EQ(going->costSoFar, 200) << "two nights of supplies";
}
