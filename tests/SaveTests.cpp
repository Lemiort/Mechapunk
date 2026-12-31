#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <bit>
#include <expected>
#include <filesystem>
#include <format>
#include <fstream>
#include <iterator>
#include <set>
#include <string>
#include <string_view>

#include <glaze/glaze.hpp>

#include "mechapunk/sim/GameTime.hpp"
#include "mechapunk/sim/Save.hpp"
#include "mechapunk/sim/World.hpp"

namespace sim = mechapunk::sim;

namespace {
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

// Applies `edit` to the parsed save and returns the edited JSON.
template <typename Edit>
std::string EditSave(const std::string& json, Edit edit) {
    sim::SaveDocument document;
    EXPECT_FALSE(glz::read_json(document, json));
    edit(document);
    return glz::write_json(document).value_or("");
}

// Appends one chronicle entry to a save document: all eight keys the format
// has for an entry, everything but the tick left empty.
void PushChronicleEntry(sim::SaveDocument& chronicle, std::uint64_t tick) {
    sim::SaveDocument entry = sim::SaveDocument::object_t{};
    entry["tick"] = tick;
    entry["kind"] = "scrapped";
    entry["robot"] = std::uint64_t{0};
    entry["otherRobot"] = std::uint64_t{0};
    entry["room"] = std::uint64_t{0};
    entry["credits"] = std::int64_t{0};
    entry["memory"] = "arrivedInCity";
    entry["account"] = std::uint64_t{0};
    chronicle.get_array().push_back(std::move(entry));
}

// Appends one project to a save document: all eight keys the format has for a
// project, one day left, `floorsDone` floors finished, `costSoFar` credits
// paid for its supplies, the shortage `reason` that started it, the
// `kind` of work the project does - a build, the only kind a save of the
// version before 74 could hold - and the nights `noticeLeft` its notice has
// left, none for a build.
void PushProject(sim::SaveDocument& projects, std::uint64_t building,
                 std::uint64_t owner, std::uint64_t floorsDone = 1,
                 std::int64_t costSoFar = 0, std::string_view reason = "homesShort") {
    sim::SaveDocument project = sim::SaveDocument::object_t{};
    project["building"] = building;
    project["owner"] = owner;
    project["daysLeft"] = std::uint64_t{1};
    project["floorsDone"] = floorsDone;
    project["costSoFar"] = costSoFar;
    project["reason"] = std::string(reason);
    project["kind"] = std::string("build");
    project["noticeLeft"] = std::uint64_t{0};
    projects.get_array().push_back(std::move(project));
}

const std::filesystem::path kFixtureDirectory{MECHAPUNK_FIXTURE_DIR};
}  // namespace

TEST(Save, RoundTripPreservesTheWorld) {
    sim::World world = sim::World::Generate({.seed = 12, .robots = 40});
    world.RunFor(sim::kMinutesPerDay + 600);
    const std::string json = Serialize(world.State());
    auto loaded = sim::DeserializeWorld(json);
    ASSERT_TRUE(loaded.has_value()) << loaded.error();
    EXPECT_EQ(Serialize(*loaded), json);
}

// Every building stands on a street edge (task X, step X4): the frontage -
// the edge's two node ids in `City::edges` order, the side and the offset -
// saves with the building like the other fields, and a load gives it back
// whole, building for building.
TEST(Save, FrontageSurvivesTheRoundTrip) {
    sim::World world = sim::World::Generate({.seed = 33, .robots = 100});
    const std::string json = Serialize(world.State());
    auto loaded = sim::DeserializeWorld(json);
    ASSERT_TRUE(loaded.has_value()) << loaded.error();
    EXPECT_EQ(Serialize(*loaded), json);
    std::size_t set = 0;
    for (const sim::Building& building : world.State().city.buildings) {
        const auto match = std::ranges::find_if(
            loaded->city.buildings,
            [&](const sim::Building& each) { return each.id == building.id; });
        ASSERT_TRUE(match != loaded->city.buildings.end()) << building.name;
        EXPECT_EQ(match->frontage, building.frontage) << building.name;
        set += building.frontage.IsSet() ? 1 : 0;
    }
    EXPECT_GT(set, 0U) << "no building stood on a street";
}

// REQ-133
TEST(Save, RaisedFloorDemandsSurviveTheRoundTrip) {
    // A city that raises a habitat (task S6, step S6a): the site's raised
    // floors record on the building the demands their plans were cut with,
    // the floor and the four market shares `HomeDemand()` asked that night.
    // A save and a load keep the list floor for floor, and saving the loaded
    // world writes it back the same - the byte-for-byte round trip is what
    // proves the key reads and writes at all.
    sim::World world = sim::World::Generate({.seed = 5, .robots = 1000});
    // A generated building was cut by no night's market: its list is empty.
    for (const sim::Building& building : world.State().city.buildings) {
        EXPECT_TRUE(building.floorDemand.empty()) << building.name;
    }
    bool siteUp = false;
    for (int day = 0; day != 40 && !siteUp; ++day) {
        world.RunFor(sim::kMinutesPerDay);
        const sim::WorldState& state = world.State();
        siteUp = std::ranges::any_of(state.projects, [&](const sim::Project& project) {
            return std::ranges::any_of(state.city.buildings, [&](const sim::Building& building) {
                return project.building == building.id &&
                       building.kind == sim::BuildingKind::Habitat;
            });
        });
    }
    ASSERT_TRUE(siteUp) << "no habitat site in 40 days";
    // One night more: a floor goes up and records its night's demand.
    world.RunFor(sim::kMinutesPerDay);

    const std::string json = Serialize(world.State());
    auto loaded = sim::DeserializeWorld(json);
    ASSERT_TRUE(loaded.has_value()) << loaded.error();
    EXPECT_EQ(Serialize(*loaded), json);
    std::size_t recorded = 0;
    for (const sim::Building& building : world.State().city.buildings) {
        const auto match = std::ranges::find_if(
            loaded->city.buildings,
            [&](const sim::Building& each) { return each.id == building.id; });
        ASSERT_TRUE(match != loaded->city.buildings.end()) << building.name;
        EXPECT_EQ(match->floorDemand, building.floorDemand) << building.name;
        recorded += building.floorDemand.empty() ? 0 : 1;
    }
    EXPECT_GT(recorded, 0U) << "the raised floor recorded no demand";
}

TEST(Save, LoadedWorldContinuesExactlyLikeTheOriginal) {
    sim::World straight = sim::World::Generate({.seed = 21, .robots = 70});
    straight.RunFor(3 * sim::kMinutesPerDay);

    sim::World first = sim::World::Generate({.seed = 21, .robots = 70});
    first.RunFor((3 * sim::kMinutesPerDay) / 2);
    auto state = sim::DeserializeWorld(Serialize(first.State()));
    ASSERT_TRUE(state.has_value()) << state.error();
    auto resumed = sim::World::FromState(std::move(*state));
    ASSERT_TRUE(resumed.has_value()) << resumed.error();
    resumed->RunFor((3 * sim::kMinutesPerDay) / 2);

    EXPECT_EQ(Serialize(resumed->State()), Serialize(straight.State()));
}

TEST(Save, FileRoundTripLeavesNoTemporaryFile) {
    const std::filesystem::path directory =
        std::filesystem::temp_directory_path() / "mechapunk-save-test";
    std::filesystem::create_directories(directory);
    const std::filesystem::path path = directory / "world.json";
    const sim::World world = sim::World::Generate({.seed = 3, .robots = 10});

    ASSERT_TRUE(sim::SaveWorldToFile(world.State(), path));
    // Saving again replaces the existing file.
    ASSERT_TRUE(sim::SaveWorldToFile(world.State(), path));
    EXPECT_FALSE(std::filesystem::exists(directory / "world.json.tmp"));

    auto loaded = sim::LoadWorldFromFile(path);
    ASSERT_TRUE(loaded.has_value()) << loaded.error();
    EXPECT_EQ(Serialize(*loaded), Serialize(world.State()));
    std::filesystem::remove_all(directory);

    EXPECT_FALSE(sim::LoadWorldFromFile(directory / "missing.json"));
}

TEST(Save, RejectsForeignNewerAndBrokenSaves) {
    const sim::World world = sim::World::Generate({.seed = 3, .robots = 10});
    const std::string json = Serialize(world.State());

    EXPECT_FALSE(sim::DeserializeWorld("not json"));
    EXPECT_FALSE(sim::DeserializeWorld(R"({"format":"other","version":1})"));

    const auto newer = sim::DeserializeWorld(
        EditSave(json, [](sim::SaveDocument& document) {
            document["version"] = sim::kCurrentSaveVersion + 1;
        }));
    ASSERT_FALSE(newer);
    EXPECT_NE(newer.error().find("not supported"), std::string::npos)
        << newer.error();

    // A save from before the oldest supported version is refused with a
    // plain message, not a missing migration.
    const auto old = sim::DeserializeWorld(
        EditSave(json, [](sim::SaveDocument& document) {
            document["version"] = sim::kOldestSupportedSaveVersion - 1;
        }));
    ASSERT_FALSE(old);
    EXPECT_NE(old.error().find("not supported"), std::string::npos) << old.error();

    // A missing field means a migration was forgotten.
    const auto missing = sim::DeserializeWorld(
        EditSave(json, [](sim::SaveDocument& document) {
            document["world"].get_object().erase("tick");
        }));
    EXPECT_FALSE(missing);

    const auto unknown = sim::DeserializeWorld(
        EditSave(json, [](sim::SaveDocument& document) {
            document["world"]["weather"] = "rain";
        }));
    EXPECT_FALSE(unknown);
}

// REQ-240
TEST(Save, ParseSaveVersionReadsTheHeadsVersion) {
    // The writer's head: the format line, then the version, prettified -
    // the menu's pre-check (decision 17) reads this much without parsing
    // the city.
    EXPECT_EQ(sim::ParseSaveVersion(
                  "{\n   \"format\": \"mechapunk-save\",\n   \"version\": 83,\n"
                  "   \"gameVersion\": \"0.94.0\","),
              83u);
    // A compact head reads the same.
    EXPECT_EQ(
        sim::ParseSaveVersion(
            R"({"format":"mechapunk-save","version":82,"gameVersion":"0.82.0",)"),
        82u);
    // Not a save's head, or no version in it.
    EXPECT_FALSE(sim::ParseSaveVersion(""));
    EXPECT_FALSE(sim::ParseSaveVersion("{\"version\": 83}"));
    EXPECT_FALSE(sim::ParseSaveVersion("{\"format\": \"other\"}"));
    EXPECT_FALSE(sim::ParseSaveVersion(
        "{\"format\": \"mechapunk-save\", \"world\": {"));
    // The version key without a number.
    EXPECT_FALSE(sim::ParseSaveVersion(
        "{\"format\": \"mechapunk-save\", \"version\": ,\"world\": {"));
    // The version stands before the world's contents: a "version" string
    // deeper in the head does not confuse the read.
    EXPECT_EQ(sim::ParseSaveVersion(
                  "{\n   \"format\": \"mechapunk-save\",\n   \"version\": 83,\n"
                  "   \"world\": {\"note\": \"version 99 inside\"}"),
              83u);
}

TEST(Save, ShippedMigrationsCoverEveryVersion) {
    for (std::uint32_t version = sim::kOldestSupportedSaveVersion;
         version < sim::kCurrentSaveVersion; ++version) {
        EXPECT_TRUE(std::ranges::any_of(
            sim::SaveMigrations(),
            [&](const sim::Migration& migration) {
                return migration.fromVersion == version;
            }))
            << "no migration from version " << version;
    }
}

TEST(Save, MigrationsRunInOrderAndReportGaps) {
    constexpr std::array kMigrations{
        sim::Migration{
            .fromVersion = 1,
            .summary = "add battery",
            .apply = [](sim::SaveDocument& world)
                -> std::expected<void, std::string> {
                world["battery"] = 100;
                return {};
            }},
        sim::Migration{
            .fromVersion = 2,
            .summary = "rename battery to charge",
            .apply = [](sim::SaveDocument& world)
                -> std::expected<void, std::string> {
                if (!world.contains("battery")) {
                    return std::unexpected("battery missing");
                }
                world["charge"] = world["battery"];
                world.get_object().erase("battery");
                return {};
            }},
    };

    sim::SaveDocument world = sim::SaveDocument::object_t{};
    ASSERT_TRUE(sim::MigrateSave(world, 1, 3, kMigrations));
    EXPECT_FALSE(world.contains("battery"));
    EXPECT_EQ(world["charge"].as<std::uint64_t>(), 100U);

    sim::SaveDocument fresh = sim::SaveDocument::object_t{};
    const auto failed = sim::MigrateSave(fresh, 2, 3, kMigrations);
    ASSERT_FALSE(failed);
    EXPECT_NE(failed.error().find("battery missing"), std::string::npos);

    EXPECT_FALSE(sim::MigrateSave(fresh, 1, 4, kMigrations));  // no 3 -> 4
    EXPECT_FALSE(sim::MigrateSave(fresh, 3, 1, kMigrations));  // downgrade
    EXPECT_TRUE(sim::MigrateSave(fresh, 3, 3, kMigrations));   // nothing to do
}

// The guideway and the lines are saved state, not something a load re-lays
// from the stations: writing a generated city and reading it back gives the
// same graph of nodes, segments, crossings and platforms and the same lines
// with their cycles and stops, and the node sides are written by name (task
// N, step N2b).
// REQ-068
TEST(Save, GuidewayAndLinesSurviveASaveRoundTrip) {
    const sim::World world = sim::World::Generate({.seed = 3, .robots = 300});
    const sim::WorldState& made = world.State();
    ASSERT_FALSE(made.city.lines.empty());
    EXPECT_FALSE(made.city.guideway.segments.empty());

    const std::string json = Serialize(made);
    EXPECT_NE(json.find("\"side\": \"a\""), std::string::npos)
        << "a segment end does not name the side of its node";
    auto loaded = sim::DeserializeWorld(json);
    ASSERT_TRUE(loaded.has_value()) << loaded.error();
    EXPECT_EQ(loaded->city.guideway, made.city.guideway);
    EXPECT_EQ(loaded->city.lines, made.city.lines);

    // And what loaded still runs: the metro is derived as it was, so the
    // city's trains are where they were.
    auto again = sim::World::FromState(std::move(*loaded));
    ASSERT_TRUE(again.has_value()) << again.error();
    EXPECT_EQ(again->State().city.guideway, made.city.guideway);
    EXPECT_EQ(again->State().city.lines, made.city.lines);
}

// The new kind reads and writes both ways: a save that names one room
// "siteOffice" deserializes, loads through FromState - a room is checked
// by floor, capacity and unique id, not by a kind table, and no robot
// lives or works in the room the test picks - and serializes back with
// the name intact.
TEST(Save, SiteOfficeRoomKindRoundTrips) {
    const sim::World world = sim::World::Generate({.seed = 3, .robots = 10});
    const std::string json = Serialize(world.State());
    std::vector<std::uint64_t> used;
    for (const sim::Robot& robot : world.State().robots) {
        used.push_back(robot.apartment.value);
        used.push_back(robot.workspace.value);
        used.push_back(robot.location.value);
        used.push_back(robot.destination.value);
    }
    std::ranges::sort(used);
    const auto edited = EditSave(json, [=](sim::SaveDocument& document) {
        for (sim::SaveDocument& building :
              document["world"]["city"]["buildings"].get_array()) {
            for (sim::SaveDocument& room : building["rooms"].get_array()) {
                const std::uint64_t id = room["id"].as<std::uint64_t>();
                // A depot's crew rooms keep it a depot: a depot with another
                // room would need a building shift. City Hall, the station and
                // the square have their own.
                if (std::binary_search(used.begin(), used.end(), id) ||
                    room["kind"].as<std::string>() == "crewRoom" ||
                    room["kind"].as<std::string>() == "civicOffice" ||
                    room["kind"].as<std::string>() == "customs" ||
                    room["kind"].as<std::string>() == "stationHall" ||
                    room["kind"].as<std::string>() == "square") {
                    continue;
                }
                room["kind"] = "siteOffice";
                return;
            }
        }
    });
    auto state = sim::DeserializeWorld(edited);
    ASSERT_TRUE(state.has_value()) << state.error();
    EXPECT_TRUE(std::ranges::any_of(state->city.buildings, [](const sim::Building& building) {
        return std::ranges::any_of(building.rooms, [](const sim::Room& room) {
            return room.kind == sim::RoomKind::SiteOffice;
        });
    }));
    auto loaded = sim::World::FromState(std::move(*state));
    ASSERT_TRUE(loaded.has_value()) << loaded.error();
    // The write direction: serializing the loaded world names the kind again.
    EXPECT_NE(Serialize(loaded->State()).find("\"siteOffice\""), std::string::npos);
}

// The two keys version 25 adds to a project read and write both ways: a save
// that names the credits a site has paid and the shortage that started it
// loads with them, and serializing what loaded names them again.
TEST(Save, ProjectCostAndReasonRoundTrips) {
    const sim::World world = sim::World::Generate({.seed = 3, .robots = 10});
    const std::string json = Serialize(world.State());
    const std::uint64_t building = world.State().city.buildings.back().id.value;
    const std::uint64_t owner = world.State().economy.organizations.front().id.value;
    const auto loaded = sim::DeserializeWorld(
        EditSave(json, [=](sim::SaveDocument& document) {
            PushProject(document["world"]["projects"], building, owner, 1, 500,
                        "jobsShort");
        }));
    ASSERT_TRUE(loaded.has_value()) << loaded.error();
    ASSERT_EQ(loaded->projects.size(), 1U);
    EXPECT_EQ(loaded->projects.front().costSoFar, 500);
    EXPECT_EQ(loaded->projects.front().reason, sim::ProjectReason::JobsShort);
    const std::string written = Serialize(loaded.value());
    EXPECT_NE(written.find("\"costSoFar\": 500"), std::string::npos) << written;
    EXPECT_NE(written.find("\"jobsShort\""), std::string::npos) << written;
}

// A redevelopment's demolition keeps its kind, its reason and the nights its
// notice has left, each written by name.
// REQ-145 REQ-146
TEST(Save, ADemolitionAndItsNoticeRoundTrip) {
    sim::WorldState state = sim::World::Generate({.seed = 3, .robots = 10}).State();
    state.projects.push_back({.building = state.city.buildings.back().id,
                              .owner = state.economy.organizations.front().id,
                              .daysLeft = 4,
                              .reason = sim::ProjectReason::Redevelopment,
                              .kind = sim::ProjectKind::Demolish,
                              .noticeLeft = 2});
    const std::string json = Serialize(state);
    EXPECT_NE(json.find("\"demolish\""), std::string::npos);
    EXPECT_NE(json.find("\"redevelopment\""), std::string::npos);
    const auto loaded = sim::DeserializeWorld(json);
    ASSERT_TRUE(loaded.has_value()) << loaded.error();
    ASSERT_EQ(loaded->projects.size(), 1U);
    EXPECT_EQ(loaded->projects.front().kind, sim::ProjectKind::Demolish);
    EXPECT_EQ(loaded->projects.front().reason, sim::ProjectReason::Redevelopment);
    EXPECT_EQ(loaded->projects.front().noticeLeft, 2);
}

// A project names a building of the city and an organization that pays
// for it, its floorsDone cannot pass the building's floors, and the list
// is sorted by building id: a save that breaks one of these is refused
// by FromState, as the chronicle's checks are.
TEST(Save, RejectsProjectsOutOfOrderOrBroken) {
    const sim::World world = sim::World::Generate({.seed = 3, .robots = 10});
    const std::string json = Serialize(world.State());
    const std::vector<sim::Building> buildings = world.State().city.buildings;
    const std::vector<sim::Organization> organizations =
        world.State().economy.organizations;
    ASSERT_GE(buildings.size(), 2U);
    ASSERT_FALSE(organizations.empty());
    const std::uint64_t owner = organizations.front().id.value;
    const std::uint64_t later = buildings.back().id.value;
    const std::uint64_t earlier = buildings[buildings.size() - 2].id.value;

    // Two real buildings, named in decreasing order.
    const auto outOfOrder = sim::DeserializeWorld(
        EditSave(json, [=](sim::SaveDocument& document) {
            PushProject(document["world"]["projects"], later, owner);
            PushProject(document["world"]["projects"], earlier, owner);
        }));
    ASSERT_TRUE(outOfOrder.has_value()) << outOfOrder.error();
    auto reordered = sim::World::FromState(std::move(*outOfOrder));
    ASSERT_FALSE(reordered);
    EXPECT_NE(reordered.error().find("out of order"), std::string::npos)
        << reordered.error();

    // A building the city does not have.
    const auto missing = sim::DeserializeWorld(
        EditSave(json, [=](sim::SaveDocument& document) {
            PushProject(document["world"]["projects"], later + 1000000U, owner);
        }));
    ASSERT_TRUE(missing.has_value()) << missing.error();
    auto unknown = sim::World::FromState(std::move(*missing));
    ASSERT_FALSE(unknown);
    EXPECT_NE(unknown.error().find("does not have"), std::string::npos)
        << unknown.error();

    // A building of the city, but no organization to pay for it.
    const auto unowned = sim::DeserializeWorld(
        EditSave(json, [=](sim::SaveDocument& document) {
            PushProject(document["world"]["projects"], later, 1000000U);
        }));
    ASSERT_TRUE(unowned.has_value()) << unowned.error();
    auto orphan = sim::World::FromState(std::move(*unowned));
    ASSERT_FALSE(orphan);
    EXPECT_NE(orphan.error().find("no organization"), std::string::npos)
        << orphan.error();

    // More floors done than the building has.
    const auto overbuilt = sim::DeserializeWorld(
        EditSave(json, [=](sim::SaveDocument& document) {
            PushProject(document["world"]["projects"], later, owner,
                        buildings.back().floors + 1);
        }));
    ASSERT_TRUE(overbuilt.has_value()) << overbuilt.error();
    auto impossible = sim::World::FromState(std::move(*overbuilt));
    ASSERT_FALSE(impossible);
    EXPECT_NE(impossible.error().find("floors done"), std::string::npos)
        << impossible.error();
}

// REQ-020
TEST(Save, RejectsChroniclesOutOfOrderOrOverfull) {
    const sim::World world = sim::World::Generate({.seed = 3, .robots = 10});
    const std::string json = Serialize(world.State());

    const auto backwards = sim::DeserializeWorld(
        EditSave(json, [](sim::SaveDocument& document) {
            auto& chronicle = document["world"]["chronicle"];
            PushChronicleEntry(chronicle, 500);
            PushChronicleEntry(chronicle, 400);
        }));
    ASSERT_TRUE(backwards.has_value()) << backwards.error();
    auto reordered = sim::World::FromState(std::move(*backwards));
    ASSERT_FALSE(reordered);
    EXPECT_NE(reordered.error().find("chronicle"), std::string::npos)
        << reordered.error();

    const auto overfull = sim::DeserializeWorld(
        EditSave(json, [](sim::SaveDocument& document) {
            auto& chronicle = document["world"]["chronicle"];
            for (std::size_t i = 0; i <= sim::kChronicleCap; ++i) {
                PushChronicleEntry(chronicle, static_cast<std::uint64_t>(i));
            }
        }));
    ASSERT_TRUE(overfull.has_value()) << overfull.error();
    auto rejected = sim::World::FromState(std::move(*overfull));
    ASSERT_FALSE(rejected);
    EXPECT_NE(rejected.error().find("chronicle"), std::string::npos)
        << rejected.error();
}


// A city made with other settings keeps them through a save and a load, and
// a save whose settings are out of range is refused.
TEST(Save, CustomSettingsSurviveSaveAndLoad) {
    sim::SimSettings custom;
    ASSERT_TRUE(sim::ApplySetting(custom, "crime.robberyPercent", 77));
    ASSERT_TRUE(sim::ApplySetting(custom, "construction.streakNights", 2));
    const sim::World world =
        sim::World::Generate({.seed = 3, .robots = 20, .settings = custom});
    const std::string json = Serialize(world.State());
    EXPECT_NE(json.find("\"robberyPercent\": 77"), std::string::npos);

    auto loaded = sim::DeserializeWorld(json);
    ASSERT_TRUE(loaded.has_value()) << loaded.error();
    EXPECT_EQ(loaded->settings, custom);
    auto again = sim::World::FromState(std::move(*loaded));
    ASSERT_TRUE(again.has_value()) << again.error();
    EXPECT_EQ(again->Settings(), custom);

    const auto broken = sim::DeserializeWorld(
        EditSave(json, [](sim::SaveDocument& document) {
            document["world"]["settings"]["crime"]["robberyPercent"] = 500;
        }));
    ASSERT_TRUE(broken.has_value()) << broken.error();
    auto refused = sim::World::FromState(std::move(*broken));
    ASSERT_FALSE(refused);
    EXPECT_NE(refused.error().find("robberyPercent"), std::string::npos) << refused.error();
}

// The stocking targets, the redevelopment's nights and the metro's and the
// walks' numbers are saved with the city, each under its own key.
// REQ-088 REQ-104 REQ-146
TEST(Save, EveryGroupOfSettingsIsSaved) {
    sim::WorldState state = sim::World::Generate({.seed = 3, .robots = 20}).State();
    state.settings.items = {.cupsPerSeat = 11, .bottlesPerSeat = 12, .drinksPerBottle = 13,
                            .platesPerSeat = 14, .mealsPerSeat = 15, .shopGoods = 16,
                            .homePlates = 17, .homeCups = 18, .fineEvery = 19};
    state.settings.construction.noticeNights = 5;
    state.settings.construction.paybackNights = 77;
    state.settings.metro.seatsPerCar = 21;
    state.settings.metro.standingPerCar = 22;
    state.settings.metro.maxRunsWaited = 9;
    state.settings.nav.elevatorPlaces = 6;
    state.settings.nav.indoorSeconds = 33;
    const auto loaded = sim::DeserializeWorld(Serialize(state));
    ASSERT_TRUE(loaded.has_value()) << loaded.error();
    EXPECT_EQ(loaded->settings, state.settings);
}

// A robot on its way keeps its route, and the city its count of riders left
// behind and each line's trains.
// REQ-088
TEST(Save, RoutesAndTrainsSurviveARoundTrip) {
    sim::World world = sim::World::Generate({.seed = 3, .robots = 300});
    world.RunFor(7 * 60);
    const auto walking = [&world] {
        return std::ranges::any_of(world.State().robots, [](const sim::Robot& robot) { return !robot.route.empty(); });
    };
    for (int minute = 0; minute != 180 && !walking(); ++minute) {
        world.RunFor(1);
    }
    sim::WorldState state = world.State();
    state.today.leftOnPlatform = 7;
    ASSERT_FALSE(state.city.lines.empty());
    state.city.lines.front().trains += 2;
    const auto loaded = sim::DeserializeWorld(Serialize(state));
    ASSERT_TRUE(loaded.has_value()) << loaded.error();
    EXPECT_EQ(loaded->today.leftOnPlatform, 7);
    EXPECT_EQ(loaded->city.lines.front().trains, state.city.lines.front().trains);
    ASSERT_EQ(loaded->robots.size(), state.robots.size());
    std::size_t steps = 0;
    for (std::size_t robot = 0; robot < state.robots.size(); ++robot) {
        const auto& made = state.robots[robot].route;
        const auto& read = loaded->robots[robot].route;
        ASSERT_EQ(read.size(), made.size()) << state.robots[robot].name;
        for (std::size_t step = 0; step < made.size(); ++step) {
            EXPECT_EQ(read[step].kind, made[step].kind);
            EXPECT_EQ(read[step].ends, made[step].ends);
            EXPECT_EQ(read[step].building, made[step].building);
            EXPECT_EQ(read[step].toFloor, made[step].toFloor);
            ++steps;
        }
    }
    EXPECT_GT(steps, 0U) << "nobody was on the way from 07:00 to 10:00";
}
