// A save that breaks one of the body's invariants is refused by a load that
// names the rule it broke: the invariants of step L2a and the wear cap of
// step L2b. The save is the game's own, with one number or one flag in one
// robot's body changed. The tests at the end do the same for the guideway and
// the metro lines of step N3.

#include <gtest/gtest.h>

#include <algorithm>
#include <expected>
#include <format>
#include <functional>
#include <string>
#include <string_view>
#include <utility>

#include <glaze/glaze.hpp>

#include "mechapunk/sim/Save.hpp"
#include "mechapunk/sim/World.hpp"

namespace sim = mechapunk::sim;

namespace {

// The save of a new town, with `edit` applied to the body of robot `robot`
// and nothing else touched, so a refusal can only be about that body.
std::string EditBody(const sim::World& world, std::size_t robot,
                     std::function<void(sim::SaveDocument&)> edit) {
    auto json = sim::SerializeWorld(world.State());
    EXPECT_TRUE(json.has_value());
    sim::SaveDocument document;
    EXPECT_FALSE(glz::read_json(document, json.value_or("")));
    edit(document["world"]["robots"][std::uint64_t{robot}]["body"]);
    return glz::write_json(document).value_or("");
}

// Reads such a save back: the load must fail, and say which rule broke.
void RejectsBody(const std::string& json, std::string_view reason) {
    auto state = sim::DeserializeWorld(json);
    ASSERT_TRUE(state.has_value()) << state.error();
    auto world = sim::World::FromState(std::move(*state));
    ASSERT_FALSE(world);
    EXPECT_NE(world.error().find(reason), std::string::npos)
        << world.error();
}

// Reads such a save back and expects it: a rule must not refuse a state the
// game itself writes, so the boundary of a rule is checked on both sides.
void AcceptsBody(const std::string& json) {
    auto state = sim::DeserializeWorld(json);
    ASSERT_TRUE(state.has_value()) << state.error();
    auto world = sim::World::FromState(std::move(*state));
    if (!world) {
        ADD_FAILURE() << world.error();
    }
}

// The save of a new city, with `edit` applied to the saved city - its guideway
// or its metro lines - and nothing else touched, so a refusal can only be about
// the track the metro runs on.
std::string EditTracks(const sim::World& world,
                       std::function<void(sim::SaveDocument&)> edit) {
    auto json = sim::SerializeWorld(world.State());
    EXPECT_TRUE(json.has_value());
    sim::SaveDocument document;
    EXPECT_FALSE(glz::read_json(document, json.value_or("")));
    edit(document["world"]["city"]);
    return glz::write_json(document).value_or("");
}

// Reads such a save back: the load must fail, and say which track rule broke.
void RejectsTracks(const std::string& json, std::string_view reason) {
    auto state = sim::DeserializeWorld(json);
    ASSERT_TRUE(state.has_value()) << state.error();
    auto world = sim::World::FromState(std::move(*state));
    ASSERT_FALSE(world);
    EXPECT_NE(world.error().find(reason), std::string::npos)
        << world.error();
}

// Reads such a save back and expects it, as AcceptsBody does for a body.
void AcceptsTracks(const std::string& json) {
    auto state = sim::DeserializeWorld(json);
    ASSERT_TRUE(state.has_value()) << state.error();
    auto world = sim::World::FromState(std::move(*state));
    if (!world) {
        ADD_FAILURE() << world.error();
    }
}

}  // namespace

// A part's condition runs from destroyed to whole and no further, in either
// direction.
// REQ-067
TEST(Validation, RejectsAPartOutOfConditionRange) {
    const sim::World world = sim::World::Generate({.seed = 3, .robots = 60});
    RejectsBody(EditBody(world, 0, [](sim::SaveDocument& body) {
        body["parts"][4]["condition"] = std::int64_t{1200};
    }), "legs in condition 1200, outside 0 to 1000");
    RejectsBody(EditBody(world, 0, [](sim::SaveDocument& body) {
        body["parts"][2]["condition"] = std::int64_t{-1};
    }), "leftHand in condition -1, outside 0 to 1000");
}

// A part that is gone has no condition left: a save that says both is a
// contradiction.
TEST(Validation, RejectsALostPartThatStillHasCondition) {
    const sim::World world = sim::World::Generate({.seed = 3, .robots = 60});
    RejectsBody(EditBody(world, 0, [](sim::SaveDocument& body) {
        body["parts"][2]["lost"] = true;
        body["parts"][2]["condition"] = std::int64_t{600};
    }), "lost its leftHand, which still has condition 600");
}

// The head and the torso are never lost, because a robot that lost one is
// scrapped instead of saved; the replaceable parts are checked by the rule
// above, so each of these two says which part it means.
TEST(Validation, RejectsALostHeadOrTorso) {
    const sim::World world = sim::World::Generate({.seed = 3, .robots = 60});
    RejectsBody(EditBody(world, 0, [](sim::SaveDocument& body) {
        body["parts"][0]["lost"] = true;
        body["parts"][0]["condition"] = std::int64_t{0};
    }), "lost its head, which a robot cannot live without");
    RejectsBody(EditBody(world, 0, [](sim::SaveDocument& body) {
        body["parts"][1]["lost"] = true;
        body["parts"][1]["condition"] = std::int64_t{0};
    }), "lost its torso, which a robot cannot live without");
}

// The hand a robot works with is one of its two hands: a save naming another
// part as its working hand is refused.
TEST(Validation, RejectsAnImpossibleDominantHand) {
    const sim::World world = sim::World::Generate({.seed = 3, .robots = 60});
    RejectsBody(EditBody(world, 0, [](sim::SaveDocument& body) {
        body["dominantHand"] = "legs";
    }), "works with a hand that is neither its left nor its right");
}

// Step L2b: the head and the torso are never in better condition than the
// robot's lasting damage allows, `max(0, kMaxWear - wear)`, which is what
// `CapBody` pins them to wherever wear grows (Body.hpp, step L3a). Hands and
// legs are not capped, because a clinic or the black market replaces them
// whole (step L12). A robot at no wear would sit at the whole cap, where one
// more condition is already outside 0 to 1000 and refused by the rule of
// step L2a, so the city's first robot with some wear is the one checked.
// REQ-067
TEST(Validation, RejectsBasicPartsAboveTheWearCap) {
    const sim::World world = sim::World::Generate({.seed = 3, .robots = 60});
    const auto state = world.State();
    std::size_t robot = 0;
    while (robot < state.robots.size() && state.robots[robot].wear == 0) {
        ++robot;
    }
    ASSERT_LT(robot, state.robots.size()) << "no robot of the city has wear";
    const auto wear = state.robots[robot].wear;
    const auto cap = sim::kMaxWear - wear;
    RejectsBody(EditBody(world, robot, [=](sim::SaveDocument& body) {
        body["parts"][0]["condition"] = std::int64_t{cap + 1};
    }), std::format("head in condition {}, above the {} its wear {} allows",
                    cap + 1, cap, wear));
    RejectsBody(EditBody(world, robot, [=](sim::SaveDocument& body) {
        body["parts"][1]["condition"] = std::int64_t{cap + 1};
    }), std::format("torso in condition {}, above the {} its wear {} allows",
                    cap + 1, cap, wear));
    // Both basic parts exactly at the cap load, which is where the game's own
    // state sits, and the hands and the legs are left as the new city has them
    // at 1000: whole, so above a cap that is below 1000 because this robot has
    // wear. That is what step L12's replaced parts look like, and the rule
    // must let them through.
    AcceptsBody(EditBody(world, robot, [=](sim::SaveDocument& body) {
        body["parts"][0]["condition"] = std::int64_t{cap};
        body["parts"][1]["condition"] = std::int64_t{cap};
    }));
}

// Step N3, part 1: the guideway is a graph of parts that exist. Every index a
// segment's end, a crossing or a platform names, and the station a platform
// belongs to, must be there, or the timetable and the view would read past the
// end of an array.
// REQ-078
TEST(Validation, RejectsTrackNamingPartsTheCityDoesNotHave) {
    const sim::World world = sim::World::Generate({.seed = 3, .robots = 100});
    const auto city = world.State().city;
    ASSERT_LT(std::size_t{1}, city.guideway.segments.size());
    ASSERT_FALSE(city.guideway.platforms.empty());
    ASSERT_FALSE(city.lines.empty());

    RejectsTracks(EditTracks(world, [](sim::SaveDocument& town) {
        town["guideway"]["segments"][0]["from"]["node"] = std::int64_t{999999};
    }), "segment 0 ends at node 999999");
    RejectsTracks(EditTracks(world, [](sim::SaveDocument& town) {
        town["guideway"]["segments"][0]["to"]["node"] = std::int64_t{999999};
    }), "segment 0 ends at node 0 or 999999");
    // A crossing of two tracks is saved as the pair of segments that cross; a
    // grid city has none, because its rows and its columns are on different
    // levels, so the pair is added broken.
    RejectsTracks(EditTracks(world, [](sim::SaveDocument& town) {
        sim::SaveDocument crossing = sim::SaveDocument::object_t{};
        crossing["first"] = std::uint64_t{0};
        crossing["second"] = std::int64_t{999999};
        auto& saved = town["guideway"]["crossings"].get_array();
        saved.push_back(std::move(crossing));
    }), "crossing 0 names segment 0 or 999999");
    RejectsTracks(EditTracks(world, [](sim::SaveDocument& town) {
        town["guideway"]["platforms"][0]["segment"] = std::int64_t{999999};
    }), "Platform 0 stands on segment 999999");
    RejectsTracks(EditTracks(world, [](sim::SaveDocument& town) {
        town["guideway"]["platforms"][0]["station"] = std::int64_t{999999};
    }), "Platform 0 belongs to station 999999");
}

// Step N3, part 2: a laid length is a measurement of the curve between the
// segment's two nodes, so it cannot be shorter than the straight between them
// nor longer than that straight doubled plus a metre; and a platform stands
// within its segment.
// REQ-078
TEST(Validation, RejectsTrackOfAnImpossibleShape) {
    const sim::World world = sim::World::Generate({.seed = 3, .robots = 100});
    ASSERT_LT(std::size_t{1}, world.State().city.guideway.segments.size());

    RejectsTracks(EditTracks(world, [](sim::SaveDocument& town) {
        town["guideway"]["segments"][0]["lengthMm"] = std::int64_t{0};
    }), "segment 0 is 0 mm long, less than the");
    RejectsTracks(EditTracks(world, [](sim::SaveDocument& town) {
        town["guideway"]["segments"][0]["lengthMm"] = std::int64_t{999999999};
    }), "segment 0 is 999999999 mm long, more than twice the");
    RejectsTracks(EditTracks(world, [](sim::SaveDocument& town) {
        town["guideway"]["platforms"][0]["centerMm"] = std::int64_t{999999};
    }), "Platform 0 is centred 999999 mm along a");
}

// Step N3, part 3: a line is a round trip over the guideway: two stations or
// more, on a level the guideway has a deck for, a cycle of moves that runs on
// and closes, and stops that lie within the cycle in the order a train reaches
// them.
// REQ-078
TEST(Validation, RejectsABrokenLine) {
    const sim::World world = sim::World::Generate({.seed = 3, .robots = 100});
    const auto city = world.State().city;
    ASSERT_FALSE(city.lines.empty());
    ASSERT_LT(std::size_t{2}, city.lines[0].cycle.size());
    ASSERT_LT(std::size_t{1}, city.lines[0].stops.size());

    RejectsTracks(EditTracks(world, [](sim::SaveDocument& town) {
        town["lines"][0]["stations"].get_array().clear();
    }), "line 0 has 0 stations, fewer than the two a line needs");
    RejectsTracks(EditTracks(world, [](sim::SaveDocument& town) {
        town["lines"][0]["level"] = std::int64_t{7};
    }), "line 0 is on level 7");
    RejectsTracks(EditTracks(world, [](sim::SaveDocument& town) {
        town["lines"][0]["cycle"].get_array().clear();
    }), "line 0 has an empty cycle");
    RejectsTracks(EditTracks(world, [](sim::SaveDocument& town) {
        town["lines"][0]["stops"][0]["move"] = std::int64_t{999999};
    }), "line 0's stop 0 stands at cycle move 999999");
    RejectsTracks(EditTracks(world, [](sim::SaveDocument& town) {
        town["lines"][0]["stops"][1]["atMm"] = std::int64_t{999999};
    }), "line 0's stop 1 stands 999999 mm along a");
    // The first two stops both at the cycle's start, where the cycle's second
    // stop should already be further along: a train would stop twice in one
    // place, so the order is refused.
    RejectsTracks(EditTracks(world, [](sim::SaveDocument& town) {
        town["lines"][0]["stops"][1]["move"] = std::int64_t{0};
        town["lines"][0]["stops"][1]["atMm"] = std::int64_t{0};
    }), "line 0's stop 1 is not later in the cycle than stop 0");
    // The second move run backwards: a train reversing in mid-line, where the
    // cycle has no reversal stop there and no driver changes ends.
    RejectsTracks(EditTracks(world, [](sim::SaveDocument& town) {
        town["lines"][0]["cycle"][1]["forward"] = false;
    }), "line 0's cycle move 0 neither continues into move 1");
    // A reversal is allowed only where the track turns: laying the next move
    // back over the one the train came in on is refused once the line's
    // reversal stop - the one with no platform - is pulled back to that move's
    // start, away from the node where a driver would change ends. Glaze's
    // `operator[]` takes a forwarding reference, so an index must be a value.
    std::size_t turn = city.lines[0].stops.size();
    for (std::size_t stop = 0; stop != city.lines[0].stops.size(); ++stop) {
        if (city.lines[0].stops[stop].platform == sim::kNoPlatform) {
            turn = stop;
        }
    }
    ASSERT_LT(turn, city.lines[0].stops.size());
    const std::size_t reverseAt = city.lines[0].stops[turn].move;
    ASSERT_GE(city.lines[0].cycle.size(), reverseAt + 2u);
    const sim::TrackMove back = city.lines[0].cycle[reverseAt];
    RejectsTracks(
        EditTracks(world, [=](sim::SaveDocument& town) {
            auto& line = town["lines"][0];
            line["cycle"][reverseAt + 1]["segment"] =
                std::uint64_t{back.segment};
            line["cycle"][reverseAt + 1]["forward"] = !back.forward;
            line["stops"][static_cast<std::size_t>(turn)]["atMm"] =
                std::int64_t{0};
        }),
        std::string("line 0's cycle move ") + std::to_string(reverseAt) +
            " neither continues into move " +
            std::to_string(reverseAt + 1u));
    // The last move of the cycle left out: the round trip stops short of the
    // platform it began at.
    RejectsTracks(EditTracks(world, [](sim::SaveDocument& town) {
        town["lines"][0]["cycle"].get_array().pop_back();
    }), "line 0's cycle does not end where it began");
}

// The rules above must not refuse the track the game lays itself: the guideway
// and the lines of a new city, written to a save and read back untouched, load.
// REQ-078
TEST(Validation, LoadsTheTrackTheCityLaidItself) {
    const sim::World world = sim::World::Generate({.seed = 3, .robots = 100});
    ASSERT_FALSE(world.State().city.lines.empty());
    AcceptsTracks(EditTracks(world, [](sim::SaveDocument&) {}));
}

// REQ-279: the five rules on what robots wear (data-model.md "Rules checked on
// load"), each broken on its own in a new town.
namespace {

void RejectsItems(const std::function<void(sim::WorldState&)>& edit,
                  std::string_view reason) {
    const sim::World world = sim::World::Generate({.seed = 5, .robots = 50});
    sim::WorldState state = world.State();
    edit(state);
    const auto valid = sim::ValidateWorldState(state);
    ASSERT_FALSE(valid);
    EXPECT_NE(valid.error().find(reason), std::string::npos) << valid.error();
}

// The first robot's first worn item of `kind`.
sim::Item& WornItem(sim::WorldState& state, sim::ItemKind kind) {
    return *std::ranges::find_if(state.items, [&](const sim::Item& item) {
        return item.place == sim::ItemPlace::Worn && item.kind == kind &&
               item.where == state.robots.front().id;
    });
}

}  // namespace

TEST(Validation, RejectsAnItemWornByNoRobot) {
    RejectsItems(
        [](sim::WorldState& state) {
            WornItem(state, sim::ItemKind::BodyPart).where = sim::EntityId{1};
        },
        "which is no robot");
}

TEST(Validation, RejectsAWornPlateAndAPartWithoutADesign) {
    RejectsItems(
        [](sim::WorldState& state) {
            sim::Item& item = WornItem(state, sim::ItemKind::BodyPart);
            item.kind = sim::ItemKind::Plate;
            item.design.clear();
        },
        "which only body parts and garments are");
    RejectsItems(
        [](sim::WorldState& state) {
            WornItem(state, sim::ItemKind::BodyPart).design.clear();
        },
        "which is not one of its kind");
}

TEST(Validation, RejectsARobotMissingAPart) {
    RejectsItems(
        [](sim::WorldState& state) {
            // The first item a robot is given is its face.
            std::erase(state.items,
                       WornItem(state, sim::ItemKind::BodyPart));
        },
        "has 0 parts for its face");
}

TEST(Validation, RejectsGarmentsThatAreNoOutfit) {
    RejectsItems(
        [](sim::WorldState& state) {
            // No suit wears the evening gown.
            WornItem(state, sim::ItemKind::Garment).design = "Evening gown";
        },
        "that are no outfit of its style");
}

TEST(Validation, RejectsRepeatedItemIds) {
    RejectsItems(
        [](sim::WorldState& state) { state.items[1].id = state.items[0].id; },
        "repeated or out-of-order id");
}
