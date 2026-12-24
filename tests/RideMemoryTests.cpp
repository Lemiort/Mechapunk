// What the metro answered, remembered: the same answers as asking it, in a
// table that neither grows with the city nor outlives a timetable.
#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

#include "mechapunk/sim/GameTime.hpp"
#include "mechapunk/sim/Metro.hpp"
#include "mechapunk/sim/RideMemory.hpp"
#include "mechapunk/sim/World.hpp"

namespace sim = mechapunk::sim;

namespace {

constexpr sim::Tick kNoon = (2 * sim::kMinutesPerDay) + (12 * 60);

sim::City CityOf(std::uint64_t seed) {
    return sim::World::Generate({.seed = seed, .robots = 2000}).State().city;
}

// What the metro itself says.
sim::RideEstimate Searched(const sim::Metro& metro, std::uint32_t from, std::uint32_t to,
                           sim::Tick at) {
    const std::vector<sim::Leg> legs = metro.Route(from, to, static_cast<double>(at));
    if (legs.empty()) {
        return {};
    }
    return {.found = true,
            .via = legs.front().toStation,
            .off = static_cast<sim::Tick>(std::ceil(legs.back().arrives))};
}

struct Question {
    std::uint32_t from{}, to{};
    sim::Tick at{};
};

// Two questions that are kept in the same place.
std::optional<std::pair<Question, Question>> Neighbours(std::uint32_t stations) {
    std::vector<std::optional<Question>> kept(sim::RideMemory::kPlaces);
    for (sim::Tick at = kNoon; at != kNoon + sim::kMinutesPerDay; ++at) {
        for (std::uint32_t from = 0; from != stations; ++from) {
            for (std::uint32_t to = 0; to != stations; ++to) {
                if (from == to) {
                    continue;
                }
                auto& place = kept[sim::RideMemory::PlaceOf(from, to, at)];
                if (place) {
                    return std::pair{*place, Question{from, to, at}};
                }
                place = Question{from, to, at};
            }
        }
    }
    return std::nullopt;
}

// REQ-272
TEST(RideMemory, SearchesTheSameQuestionOnce) {
    const sim::Metro metro(CityOf(3));
    sim::RideMemory memory;
    const sim::RideEstimate first = memory.Ask(metro, 0, 1, kNoon);
    EXPECT_TRUE(first.found);
    EXPECT_EQ(first, Searched(metro, 0, 1, kNoon));
    EXPECT_EQ(memory.Ask(metro, 0, 1, kNoon), first);
    EXPECT_EQ(memory.Searches(), 1U);
    // Another minute and the way back are other questions.
    EXPECT_EQ(memory.Ask(metro, 0, 1, kNoon + 1), Searched(metro, 0, 1, kNoon + 1));
    EXPECT_EQ(memory.Ask(metro, 1, 0, kNoon), Searched(metro, 1, 0, kNoon));
    EXPECT_EQ(memory.Searches(), 3U);
}

// REQ-272
TEST(RideMemory, QuestionsThatShareAPlaceAreNotMixedUp) {
    const sim::City city = CityOf(3);
    const sim::Metro metro(city);
    const auto pair = Neighbours(static_cast<std::uint32_t>(city.stations.size()));
    ASSERT_TRUE(pair.has_value());
    sim::RideMemory memory;
    for (int round = 0; round != 2; ++round) {
        for (const Question& asked : {pair->first, pair->second}) {
            EXPECT_EQ(memory.Ask(metro, asked.from, asked.to, asked.at),
                      Searched(metro, asked.from, asked.to, asked.at));
        }
    }
    EXPECT_EQ(memory.Searches(), 4U);
}

// The same two stations at two minutes that share a place, weeks apart.
// REQ-272
TEST(RideMemory, AMinuteWeeksLaterIsAnotherQuestion) {
    const sim::Metro metro(CityOf(3));
    const std::size_t place = sim::RideMemory::PlaceOf(0, 1, kNoon);
    sim::Tick later = kNoon + 1;
    while (sim::RideMemory::PlaceOf(0, 1, later) != place) {
        ++later;
    }
    sim::RideMemory memory;
    EXPECT_EQ(memory.Ask(metro, 0, 1, kNoon), Searched(metro, 0, 1, kNoon));
    EXPECT_EQ(memory.Ask(metro, 0, 1, later), Searched(metro, 0, 1, later));
    EXPECT_EQ(memory.Searches(), 2U);
}

// A town with one line and a station off it: no train goes there.
// REQ-272
TEST(RideMemory, RemembersThatThereIsNoRide) {
    sim::City city = CityOf(3);
    city.lines.resize(1);
    const auto& served = city.lines.front().stations;
    std::uint32_t off = 0;
    while (std::ranges::find(served, off) != served.end()) {
        ++off;
    }
    ASSERT_LT(off, city.stations.size());
    const sim::Metro metro(city);
    sim::RideMemory memory;
    EXPECT_FALSE(memory.Ask(metro, served.front(), off, kNoon).found);
    EXPECT_FALSE(memory.Ask(metro, served.front(), off, kNoon).found);
    EXPECT_EQ(memory.Searches(), 1U);
}

// REQ-272
TEST(RideMemory, ANewTimetableEmptiesIt) {
    sim::City city = CityOf(3);
    sim::RideMemory memory;
    const std::uint32_t last = static_cast<std::uint32_t>(city.stations.size()) - 1;
    for (std::uint32_t trains = 1; trains != 6; ++trains) {
        for (sim::TransitLine& line : city.lines) {
            line.trains = trains;
        }
        // The metro before this one is gone, and its timetable's memory is free
        // to be given to this one's.
        const auto metro = std::make_unique<const sim::Metro>(city);
        for (sim::Tick at = kNoon; at != kNoon + 40; ++at) {
            EXPECT_EQ(memory.Ask(*metro, 0, last, at), Searched(*metro, 0, last, at))
                << trains << " trains, minute " << at;
        }
        EXPECT_EQ(memory.Searches(), std::uint64_t{40} * trains);
    }
}

}  // namespace
