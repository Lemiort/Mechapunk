#include <gtest/gtest.h>

#include <algorithm>
#include <cstdint>
#include <fstream>
#include <filesystem>
#include <iterator>
#include <map>
#include <set>
#include <string>
#include <utility>

#include "mechapunk/sim/GameTime.hpp"
#include "mechapunk/sim/Metro.hpp"
#include "mechapunk/sim/Route.hpp"
#include "mechapunk/sim/Save.hpp"
#include "mechapunk/sim/World.hpp"

namespace sim = mechapunk::sim;

namespace {
// The fixture tests' two helpers, moved with them (task O, step O3d: the save
// fixture tests got their own file to keep SaveTests.cpp inside the budget).
std::string Serialize(const sim::WorldState& state) {
    auto json = sim::SerializeWorld(state);
    EXPECT_TRUE(json.has_value());
    return json.value_or("");
}

std::string ReadText(const std::filesystem::path& path) {
    std::ifstream file(path, std::ios::binary);
    std::string text{std::istreambuf_iterator<char>(file),
                     std::istreambuf_iterator<char>()};
    std::erase(text, '\r');
    return text;
}

const std::filesystem::path kFixtureDirectory{MECHAPUNK_FIXTURE_DIR};
}  // namespace

// The committed fixture was written by the current save version. Saving it
// again must reproduce it byte for byte; when the format changes on purpose,
// bump kCurrentSaveVersion and kGameVersion, raise kOldestSupportedSaveVersion
// with them and replace the fixture, writing no migration (see
// tests/fixtures/saves/README.md).
// REQ-035
// REQ-037
// REQ-183
TEST(Save, CurrentVersionFixtureLoadsAndRoundTrips) {
    const std::filesystem::path path =
        kFixtureDirectory / "saves" / "v105-city.json";
    const std::string fixture = ReadText(path);
    ASSERT_FALSE(fixture.empty()) << "missing " << path.string();

    auto state = sim::DeserializeWorld(fixture);
    ASSERT_TRUE(state.has_value()) << state.error();
    EXPECT_EQ(Serialize(*state), fixture);
    // From version 28 the simulation's settings are saved with the city; this
    // fixture was made with the defaults.
    EXPECT_EQ(state->settings, sim::SimSettings{});
    // Saved with City Hall collecting taxes,
    EXPECT_GT(state->history.back().counted.wageTax, 0);
    // Saved with venues asking more and less than usual, rents moved,
    EXPECT_TRUE(std::ranges::any_of(state->city.buildings, [](const sim::Building& building) {
        return std::ranges::any_of(building.rooms, [](const sim::Room& room) {
            return sim::IsVenue(room.kind) && room.pricePercent != 100;
        });
    }));
    EXPECT_TRUE(std::ranges::any_of(state->economy.rentPercent,
                                    [](std::int64_t percent) { return percent != 100; }));
    // robots still in dorms and others moved on,
    std::set<sim::ApartmentClass> lived;
    for (const sim::Robot& robot : state->robots) {
        for (const sim::Building& building : state->city.buildings) {
            for (const sim::Room& room : building.rooms) {
                if (room.id == robot.apartment) {
                    lived.insert(room.apartmentClass);
                }
            }
        }
    }
    EXPECT_TRUE(lived.contains(sim::ApartmentClass::Dorm));
    EXPECT_GE(lived.size(), 2U);
    // venue staff,
    EXPECT_TRUE(std::ranges::any_of(state->robots, [&](const sim::Robot& robot) {
        for (const sim::Building& building : state->city.buildings) {
            for (const sim::Room& room : building.rooms) {
                if (room.id == robot.workspace && sim::IsVenue(room.kind)) {
                    return true;
                }
            }
        }
        return false;
    }));
    // tenants, savers, robots and a corporation in debt, scrapped
    // robots still remembered, and days of statistics.
    EXPECT_TRUE(std::ranges::any_of(state->robots, [&](const sim::Robot& robot) {
        for (const sim::Building& building : state->city.buildings) {
            for (const sim::Room& room : building.rooms) {
                if (room.id == robot.apartment && room.owner != robot.id) {
                    return true;
                }
            }
        }
        return false;
    }));
    EXPECT_TRUE(std::ranges::any_of(state->robots,
                                    [](const sim::Robot& robot) { return robot.savings > 0; }));
    EXPECT_GT(state->economy.loans.size(), 1U);
    // No robot of this town was scrapped in its twenty days, so its
    // `departed` is empty; LifeCycle.TheCityRenewsItself saves a city that
    // scrapped some and reads them back.
    EXPECT_GT(state->history.size(), 10U);
    EXPECT_FALSE(state->economy.emissions.empty());
    // The fixture carries friendships and memories.
    EXPECT_TRUE(std::ranges::any_of(state->robots, [](const sim::Robot& robot) {
        return !robot.bonds.empty() && !robot.memories.empty();
    }));
    EXPECT_GT(state->weather.spells, 10U);
    // Police stations and metro depots with crew rooms; officers here can
    // walk a patrol leg, so this asserts nothing about who happens to be
    // mid patrol at the saved minute.
    EXPECT_TRUE(std::ranges::any_of(state->city.buildings, [](const sim::Building& building) {
        return std::ranges::any_of(building.rooms, [](const sim::Room& room) {
            return room.kind == sim::RoomKind::PoliceStation ||
                   room.kind == sim::RoomKind::CrewRoom;
        });
    }));
    // Saved in a city that has gangs, and a chronicle that already tells a
    // story: the recording step exists, so notable events were kept while
    // this fixture ran. The round trip above is what proves the save
    // carries the keys at all.
    EXPECT_FALSE(state->gangs.empty());
    EXPECT_FALSE(state->chronicle.empty());
    // And from version 21 the story names accounts: an entry for an
    // emission or for a unit opening or closing carries the account its
    // money moved for, so the fixture's chronicle has at least one entry
    // with a valid account.
    EXPECT_TRUE(std::ranges::any_of(state->chronicle,
                                    [](const sim::ChronicleEntry& entry) {
                                        return entry.account.IsValid();
                                    }));
    // Versions 22 to 79 saved free corner plots; from version 80 (task X,
    // step X7c3) the free land is the land itself, so there are none.
    // And from version 23 the world saves its projects: buildings under
    // construction, with their site offices (version 24). The town of version
    // 85 raised no site in its twenty days; `ATownThatBuildsRoundTrips` below
    // proves both read and write with data in them.
    // And from version 25 a project carries the credits its site has paid
    // for its supplies and the shortage that started it (step D5b2). This
    // fixture raised no site, so its list is empty and the hand-written save
    // in `ProjectCostAndReasonRoundTrips` is what proves the keys read and
    // write.
    // And from version 26 the daily statistics count construction (step D5e2):
    // the sites the review started and ended in a day, and the robots whose
    // job is a site office. Every site that still stands was started on a
    // counted day; the builders are in `ATownThatBuildsRoundTrips`.
    std::int64_t started = state->today.projectsStarted;
    std::int64_t finished = state->today.projectsFinished;
    for (const sim::DailyStats& day : state->history) {
        started += day.counted.projectsStarted;
        finished += day.counted.projectsFinished;
    }
    // A redevelopment's demolition is not counted as a site started.
    EXPECT_GE(started - finished,
              std::ranges::count_if(state->projects, [](const sim::Project& p) {
                  return p.reason != sim::ProjectReason::Redevelopment;
              }));
    // And from version 27 every building names the style it is dressed in
    // (task I, step I1b): its massing and its roof, which change nothing a
    // robot does. The round trip above is what proves the key is written and
    // read back; what is checked here is that the fixture's town wears more
    // than one style and that each building carries the one its own id, kind
    // and floor count give it.
    {
        // A site rising carries the style of the building it will be, read of
        // the height the site will reach the night it started (task X,
        // Construction.cpp): its standing floors and the nights left add up
        // to that height until the site ends, so a rising building's style
        // equals `StyleOf` of the two together.
        std::map<std::uint64_t, std::uint32_t> rising;
        for (const sim::Project& project : state->projects) {
            if (project.kind == sim::ProjectKind::Build &&
                project.daysLeft > 0) {
                rising[project.building.value] = project.daysLeft;
            }
        }
        std::set<sim::BuildingStyle> styles;
        for (const sim::Building& building : state->city.buildings) {
            const auto nights = rising.find(building.id.value);
            const std::uint32_t height =
                building.floors + (nights == rising.end() ? 0U : nights->second);
            // The seed dormitory carries `BuildingStyle::Dorm`, which
            // `StyleOf` never gives (task S5a); S6's rooms make the switch
            // complete, so every other building still equals `StyleOf`.
            // A venue workplace or building carries its own style (tasks S8b, S8c).
            if (building.style != sim::BuildingStyle::Dorm &&
                !(building.style >= sim::BuildingStyle::Mall &&
                  building.style < sim::BuildingStyle::Dorm)) {
                EXPECT_EQ(building.style,
                          sim::StyleOf(building.kind, building.id, height))
                    << building.name;
            }
            styles.insert(building.style);
        }
        EXPECT_GE(styles.size(), 2U);
    }
    // And from version 42 every robot carries its five body parts (task L,
    // step L1): head, torso, left hand, right hand and legs, each with a
    // condition from 0 to 1000 and a lost flag, plus the hand it works with,
    // written by name. A robot this game built starts with whole hands and
    // legs and nothing lost, and its head and its torso follow its wear in
    // both directions (step L3a caps them wherever wear grows and mends them
    // where a clinic takes wear away), so each of the two carries exactly
    // `max(0, kMaxWear - wear)`: this fixture's oldest robots sit well below
    // whole, and the one robot whose wear reached `kMaxWear` sits at 0 and is
    // scrapped at the next midnight, which is the day this test then runs.
    // Nothing wears a part by itself yet, so the round trip above is what
    // proves the keys are written and read back at all.
    {
        bool capped = false;
        bool worn = false;
        std::set<sim::BodyPart> hands;
        for (const sim::Robot& robot : state->robots) {
            EXPECT_EQ(robot.body.parts.size(), 5U);
            // The cap step L3a holds in every state this game writes, and the
            // rule part L2b6 adds to `ValidateWorldState` refuses more.
            const std::int32_t cap =
                std::max<std::int32_t>(0, sim::kMaxWear - robot.wear);
            const std::int32_t head =
                sim::Part(robot.body, sim::BodyPart::Head).condition;
            // Never above the cap; an injury (step L6) can leave a basic part
            // below it, so it is no longer exactly the cap.
            EXPECT_LE(head, cap) << robot.name;
            EXPECT_LE(sim::Part(robot.body, sim::BodyPart::Torso).condition, cap)
                << robot.name;
            EXPECT_GE(head, 0);
            EXPECT_LE(head, 1000);
            capped = capped || head < 1000;
            for (const sim::BodyPart part :
                {sim::BodyPart::LeftHand, sim::BodyPart::RightHand,
                 sim::BodyPart::Legs}) {
                // Walking and work wear them (steps L4 and L5); only the
                // head and the torso are pinned to the wear.
                EXPECT_GE(sim::Part(robot.body, part).condition, 0) << robot.name;
                EXPECT_LE(sim::Part(robot.body, part).condition, 1000) << robot.name;
                worn = worn || sim::Part(robot.body, part).condition < 1000;
                EXPECT_FALSE(sim::Part(robot.body, part).lost) << robot.name;
            }
            hands.insert(robot.body.dominantHand);
        }
        EXPECT_TRUE(capped);
        EXPECT_TRUE(worn) << "nobody's hands or legs wore in nineteen days";
        // One robot in ten works with its left hand, so both names occur here.
        EXPECT_EQ(hands.size(), 2U);
    }

    // And from version 52 the city saves its guideway and its metro lines
    // (task N, step N2b): the track of the elevated metro as nodes and Bézier
    // segments with their laid lengths, crossings and platforms, and one
    // saved line per row and column of stations, each a cycle of moves with
    // its stops. The round trip above is what proves the keys are written and
    // read back; what is checked here is that this town really has track, that
    // its lines are the ones `Metro` derives from the stations in the same
    // order and on the level of their axis, and that every station a line
    // serves has a platform on each of its tracks. Step N3 is what will check
    // a loaded guideway against the rules, so these checks stay light.
    {
        const sim::City& city = state->city;
        const sim::Metro metro(city);
        ASSERT_FALSE(metro.Lines().empty());
        ASSERT_EQ(city.lines.size(), metro.Lines().size());
        EXPECT_FALSE(city.guideway.segments.empty());
        std::size_t servedStops = 0;
        for (std::size_t index = 0; index != city.lines.size(); ++index) {
            EXPECT_EQ(city.lines[index].stations, metro.Lines()[index].stations)
                << index;
            EXPECT_EQ(static_cast<unsigned>(city.lines[index].level),
                      metro.Lines()[index].axis == sim::LineAxis::Row ? 0U : 1U)
                << index;
            EXPECT_FALSE(city.lines[index].cycle.empty()) << index;
            EXPECT_FALSE(city.lines[index].stops.empty()) << index;
            for (const sim::LineStop& stop : city.lines[index].stops) {
                EXPECT_LT(stop.move, city.lines[index].cycle.size()) << index;
            }
            servedStops += city.lines[index].stations.size();
        }
        EXPECT_EQ(city.guideway.platforms.size(), 2 * servedStops)
            << "a platform per station per track";
        for (const sim::Platform& platform : city.guideway.platforms) {
            EXPECT_LT(platform.station, city.stations.size());
            EXPECT_LT(platform.segment, city.guideway.segments.size());
        }
    }
    // And from version 59 a robot that was walking when this save was written
    // carries the steps of its trip (task O, step O3a): the route is what the
    // view and the inspector will follow in step O3c, so it must be there and
    // end at the minute `nextActionAt` names, while a robot at rest or at work
    // has none. The round trip above is what proves the keys - the kind of
    // step by name, its two times, the rooms, nodes and platforms it names
    // and the run, the stops and the line of a ride - read and write at all;
    // step O3b is what will check a loaded route against the rules.
    {
        std::size_t walking = 0;
        for (const sim::Robot& robot : state->robots) {
            if (robot.activity == sim::RobotActivity::Walking) {
                ++walking;
                EXPECT_FALSE(robot.route.empty()) << robot.name;
                EXPECT_EQ(sim::ArrivalTick(robot.route), robot.nextActionAt)
                    << robot.name;
            } else {
                EXPECT_TRUE(robot.route.empty()) << robot.name;
            }
        }
        EXPECT_GT(walking, 0U)
            << "nobody was walking at the minute this save was taken";
    }
    // And from version 60 a robot saves no copy of the metro ride of its walk:
    // the five fields `rideFrom`, `rideVia`, `rideTo`, `boardsAt` and
    // `alightsAt` went (task O, step O3d), and `sim::RideOf` answers a trip's
    // metro part from its steps instead - the line, the run and the two stops
    // of the first and the last ride, the minute it stepped onto its boarding
    // platform and the minute it left the last train. What proves the format
    // here is that this fixture's JSON names none of the old keys, since a
    // hundred-robot town walks more than it rides and no robot was on a train
    // at the minute it was written; what is checked of every robot is that a
    // span, when its steps do name a ride, lies inside its walk on a line of
    // this city.
    EXPECT_EQ(fixture.find("\"rideFrom\""), std::string::npos);
    EXPECT_EQ(fixture.find("\"rideVia\""), std::string::npos);
    EXPECT_EQ(fixture.find("\"rideTo\""), std::string::npos);
    EXPECT_EQ(fixture.find("\"boardsAt\""), std::string::npos);
    EXPECT_EQ(fixture.find("\"alightsAt\""), std::string::npos);
    for (const sim::Robot& robot : state->robots) {
        const auto span = sim::RideOf(robot.route);
        if (!span) {
            continue;
        }
        EXPECT_EQ(robot.activity, sim::RobotActivity::Walking) << robot.name;
        EXPECT_LT(span->alightsAt, static_cast<double>(robot.nextActionAt) + 1.0)
            << robot.name;
        EXPECT_LT(span->line, state->city.lines.size()) << robot.name;
        EXPECT_LT(span->alightLine, state->city.lines.size()) << robot.name;
    }
    // And from version 66 the city saves its items (task P, step P2b): the
    // plates, cups, tools and weapons of the city, sorted by id, each with
    // its kind, material, quality, count, condition, owner and place named
    // by name. Generation stocks the city with them (step P2c), so this
    // town's list is full: the homes hold their plates and cups, the venues
    // their equipment and stock and the workplaces their tools, all in
    // rooms - nobody holds an item until task P4. From version 84 every
    // robot also wears its body parts and a suit (REQ-279). The items' ids come from
    // their own counter (version 67, step P2c), raised to kItemIdsBase so
    // they never meet an entity's id and never shift one; the byte-for-byte
    // round trip above is what proves they survive a save and a load.
    // REQ-105 REQ-108
    EXPECT_FALSE(state->items.empty());
    {
        const sim::RoomIndex rooms(state->city);
        std::set<sim::RoomKind> stocked;
        for (const sim::Item& item : state->items) {
            ASSERT_GE(item.id.value, sim::kItemIdsBase) << item.id.value;
            if (item.place == sim::ItemPlace::Worn) {
                EXPECT_FALSE(item.design.empty()) << item.id.value;
                continue;
            }
            if (item.count == 0) {
                continue;  // Used up since midnight, and nowhere. REQ-322
            }
            if (item.place == sim::ItemPlace::Held) {
                // Shopping on its way home. REQ-323
                EXPECT_TRUE(std::ranges::contains(state->robots, item.where, &sim::Robot::id)) << item.id.value;
                continue;
            }
            ASSERT_EQ(item.place, sim::ItemPlace::Room) << item.id.value;
            const auto where = rooms.Find(item.where);
            ASSERT_TRUE(where.has_value()) << item.id.value;
            stocked.insert(where->room->kind);
        }
        EXPECT_TRUE(stocked.contains(sim::RoomKind::Apartment));
        EXPECT_TRUE(std::ranges::any_of(stocked, [](sim::RoomKind kind) {
            return sim::IsVenue(kind);
        }));
        // Its workplaces hold no tools: `ATownThatBuildsRoundTrips` has some.
    }
    // And from version 73 a habitat's construction-raised floors carry the
    // demand their plans were cut with (task S6, step S6a): floor to demand
    // per raised floor, empty for a generated building. Whether this small
    // town raised one changes from version to version, so what is checked here
    // is that only a habitat has them, and only floors it has;
    // `ATownThatBuildsRoundTrips` below has some for certain, and `RaisedFloorsRecordTheDemandTheirPlanRead` in
    // tests/ConstructionDemandTests.cpp recounts a raise's demands.
    for (const sim::Building& building : state->city.buildings) {
        for (const auto& raised : building.floorDemand) {
            EXPECT_EQ(building.kind, sim::BuildingKind::Habitat) << building.name;
            EXPECT_LT(raised.floor, building.floors) << building.name;
        }
    }

    auto world = sim::World::FromState(std::move(*state));
    ASSERT_TRUE(world.has_value()) << world.error();
    world->RunFor(sim::kMinutesPerDay);
    EXPECT_TRUE(sim::ValidateWorldState(world->State()));
}

// What the fixture's town of a hundred robots has no example of, in a town
// three times its size: a building site with its office, floors raised with the
// demand they were cut with, and tools at the workplaces.
// REQ-035 REQ-105
TEST(Save, ATownThatBuildsRoundTrips) {
    sim::World world = sim::World::Generate({.seed = 16, .robots = 300});
    world.RunFor(28440);
    const std::string saved = Serialize(world.State());
    auto state = sim::DeserializeWorld(saved);
    ASSERT_TRUE(state.has_value()) << state.error();
    EXPECT_EQ(Serialize(*state), saved);

    EXPECT_FALSE(state->projects.empty());
    bool office = false;
    bool demand = false;
    for (const sim::Building& building : state->city.buildings) {
        demand = demand || !building.floorDemand.empty();
        for (const sim::Room& room : building.rooms) {
            office = office || room.kind == sim::RoomKind::SiteOffice;
        }
    }
    EXPECT_TRUE(office);
    EXPECT_TRUE(demand);
    EXPECT_TRUE(std::ranges::any_of(state->history,
                                    [](const sim::DailyStats& day) { return day.buildersEmployed > 0; }));
    const sim::RoomIndex rooms(state->city);
    // The room may have changed its trade since; the tools stay in it. A site's
    // wrenches come only if its owner has the money.
    EXPECT_TRUE(std::ranges::any_of(state->items, [&](const sim::Item& item) {
        return (item.kind == sim::ItemKind::Wrench || item.kind == sim::ItemKind::Scanner) && item.place == sim::ItemPlace::Room &&
               rooms.Find(item.where).has_value();
    }));
}
