// The rows of the line and station pages (task N, step N9), from a generated
// city's metro.
#include <gtest/gtest.h>

#include <algorithm>

#include "LineLists.hpp"
#include "mechapunk/sim/Centre.hpp"
#include "mechapunk/sim/World.hpp"

namespace sim = mechapunk::sim;
using mechapunk::FactsOf;
using mechapunk::kNoLine;
using mechapunk::LineName;
using mechapunk::LinesAt;
using mechapunk::PlatformsAt;

TEST(LineLists, ALineHasItsStationsLengthAndTrains) {
    const sim::World world = sim::World::Generate({.seed = 3, .robots = 1000});
    const sim::City& city = world.State().city;
    const sim::Metro metro(city);
    ASSERT_FALSE(city.lines.empty());
    const auto facts = FactsOf(city, metro, 0);
    EXPECT_EQ(LineName(0), "Line 1");
    EXPECT_EQ(facts.stations, city.lines[0].stations);
    EXPECT_GT(facts.lengthKm, 0.0);
    EXPECT_EQ(facts.curves, 0U) << "a generated grid line runs straight";
    EXPECT_TRUE(facts.sharesWith.empty());
    EXPECT_EQ(facts.trains, metro.Lines()[0].trains);
    EXPECT_GT(facts.roundTripMinutes, 0.0);
    // Its length is the meters between its end stations, a little more where it
    // dives below the centre.
    EXPECT_GE(facts.lengthKm * 1000.0, metro.Lines()[0].meters.back() - 1.0);
    EXPECT_LE(facts.lengthKm * 1000.0, metro.Lines()[0].meters.back() * 1.01);
}

TEST(LineLists, AStationListsItsPlatformsAndLines) {
    const sim::World world = sim::World::Generate({.seed = 3, .robots = 1000});
    const sim::City& city = world.State().city;
    // A station where a row line and a column line cross.
    for (std::uint32_t station = 0; station < city.stations.size(); ++station) {
        const auto lines = LinesAt(city, station);
        if (lines.size() < 2) {
            continue;
        }
        const auto rows = PlatformsAt(city, station);
        ASSERT_EQ(rows.size(), 4U) << "two platforms for each line";
        for (const auto& row : rows) {
            EXPECT_NE(row.line, kNoLine);
            const sim::CityNode& node = city.nodes[city.stations[station].node.value];
            const bool alongX = city.lines[row.line].level == 0;
            EXPECT_EQ(row.deckMeters * 1000.0, sim::DeckAt(city, node, alongX));
        }
        EXPECT_NE(rows.front().deckMeters, rows.back().deckMeters) << "the two lines at two heights";
        return;
    }
    FAIL() << "no station two lines serve";
}
