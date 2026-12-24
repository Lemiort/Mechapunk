// The lists of free homes a night's review searches: always the home a walk
// through every apartment in the city's order finds.
#include <gtest/gtest.h>

#include <cstdint>
#include <limits>
#include <optional>
#include <vector>

#include "FreeHomes.hpp"
#include "mechapunk/sim/Random.hpp"

namespace sim = mechapunk::sim;

namespace {

// The free home `better` prefers of those `allowed`: the first of equals.
template <typename Better, typename Allowed>
std::optional<sim::EntityId> Walk(const std::vector<sim::HomeOffer>& homes, const Better& better,
                                  const Allowed& allowed) {
    const sim::HomeOffer* best = nullptr;
    for (const sim::HomeOffer& home : homes) {
        if (home.free && allowed(home) && (best == nullptr || better(home.rent, best->rent))) {
            best = &home;
        }
    }
    return best != nullptr ? std::optional{best->room} : std::nullopt;
}

const auto kCheaper = [](std::int64_t a, std::int64_t b) { return a < b; };
const auto kDearer = [](std::int64_t a, std::int64_t b) { return a > b; };

// The rules as the review of homes states them, in credits and nights.
std::optional<sim::EntityId> RentersPick(const std::vector<sim::HomeOffer>& homes,
                                         std::int64_t own, std::int64_t money,
                                         std::int64_t nights) {
    return Walk(homes, kDearer, [&](const sim::HomeOffer& home) {
        return !home.dorm && home.rent > own && home.rent * nights <= money;
    });
}
std::optional<sim::EntityId> OwnersPick(const std::vector<sim::HomeOffer>& homes, std::int64_t own,
                                        std::int64_t money, std::int64_t priceNights,
                                        std::int64_t nights) {
    return Walk(homes, kDearer, [&](const sim::HomeOffer& home) {
        return !home.dorm && home.rent > own &&
               (home.rent * priceNights) + (nights * home.rent) <= money;
    });
}
std::optional<sim::EntityId> SharersPick(const std::vector<sim::HomeOffer>& homes,
                                         std::int64_t money, std::int64_t nights) {
    return Walk(homes, kDearer, [&](const sim::HomeOffer& home) {
        return !home.dorm && home.sleeps >= 2 &&
               (home.rent + home.sleeps - 1) / home.sleeps * nights <= money;
    });
}

void ExpectSamePicks(const std::vector<sim::HomeOffer>& homes, const sim::FreeHomes& lists,
                     sim::Pcg32& random) {
    EXPECT_EQ(lists.Cheapest(),
              Walk(homes, kCheaper, [](const sim::HomeOffer&) { return true; }));
    for (int n = 0; n != 20; ++n) {
        const std::int64_t own = random.UniformInt(0, 14);
        const std::int64_t money = static_cast<std::int64_t>(random.UniformInt(0, 400)) - 20;
        const std::int64_t nights = random.UniformInt(0, 12);
        const std::int64_t priceNights = random.UniformInt(0, 30);
        EXPECT_EQ(lists.Dearest(own, sim::MostRent(money, nights)),
                  RentersPick(homes, own, money, nights))
            << own << ' ' << money << ' ' << nights;
        EXPECT_EQ(lists.Dearest(own, sim::MostRent(money, priceNights + nights)),
                  OwnersPick(homes, own, money, priceNights, nights))
            << own << ' ' << money << ' ' << priceNights << ' ' << nights;
        EXPECT_EQ(lists.DearestToShare(sim::MostRent(money, nights)),
                  SharersPick(homes, money, nights))
            << money << ' ' << nights;
    }
}

// Few different rents, so that most homes have equals.
std::vector<sim::HomeOffer> SomeHomes(sim::Pcg32& random, std::uint32_t count) {
    std::vector<sim::HomeOffer> homes;
    for (std::uint32_t n = 0; n != count; ++n) {
        homes.push_back({.room = sim::EntityId{1000 - n},  // Ids say nothing about the order.
                         .rent = random.UniformInt(1, 15),
                         .sleeps = random.UniformInt(1, 3),
                         .dorm = random.UniformInt(0, 3) == 0,
                         .free = random.UniformInt(0, 2) != 0});
    }
    return homes;
}

// REQ-274
TEST(FreeHomes, FindTheHomeAWalkThroughTheCityFinds) {
    sim::Pcg32 random = sim::Pcg32::FromSeed(4, 1);
    for (int round = 0; round != 200; ++round) {
        const auto homes = SomeHomes(random, random.UniformInt(0, 40));
        ExpectSamePicks(homes, sim::FreeHomes(homes), random);
    }
}

// REQ-274
TEST(FreeHomes, FollowTheMovesOfTheNight) {
    sim::Pcg32 random = sim::Pcg32::FromSeed(5, 1);
    auto homes = SomeHomes(random, 60);
    sim::FreeHomes lists(homes);
    for (int move = 0; move != 500; ++move) {
        sim::HomeOffer& home = homes[random.UniformInt(0, 59)];
        // Asking for what is so already changes nothing.
        home.free = random.UniformInt(0, 1) == 0;
        if (home.free) {
            lists.GiveBack(home.room);
        } else {
            lists.Take(home.room);
        }
        ExpectSamePicks(homes, lists, random);
    }
}

// A home in a building going up is not offered, so moving out of one does not
// put it on the lists.
// REQ-274
TEST(FreeHomes, AHomeThatWasNotOfferedStaysOff) {
    sim::FreeHomes lists({{.room = sim::EntityId{1}, .rent = 5}});
    lists.GiveBack(sim::EntityId{2});
    lists.Take(sim::EntityId{2});
    lists.Take(sim::EntityId{1});
    EXPECT_EQ(lists.Cheapest(), std::nullopt);
    lists.GiveBack(sim::EntityId{1});
    EXPECT_EQ(lists.Cheapest(), sim::EntityId{1});
}

// REQ-274
TEST(FreeHomes, MostRentFollowsMoneyAndNights) {
    EXPECT_EQ(sim::MostRent(100, 30), 3);
    EXPECT_EQ(sim::MostRent(0, 30), 0);
    EXPECT_LT(sim::MostRent(-1, 30), 0);
    EXPECT_LT(sim::MostRent(-1, 0), 0);
    EXPECT_EQ(sim::MostRent(0, 0), std::numeric_limits<std::int64_t>::max());
}

}  // namespace
