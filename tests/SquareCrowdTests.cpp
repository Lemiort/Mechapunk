// REQ-313
// The crowd round the performer of the square (SquareCrowd.hpp).

#include <gtest/gtest.h>

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <vector>

#include <glm/geometric.hpp>

#include "CentreLook.hpp"
#include "SquareCrowd.hpp"

using namespace mechapunk;

namespace {

constexpr double kPicture = 0.02;  // Minutes.
constexpr std::size_t kGuests = 60;

float Apart(glm::vec3 a, glm::vec3 b) { return std::hypot(a.x - b.x, a.z - b.z); }

std::vector<SquareGuest> Guests(double leavesAt) {
    std::vector<SquareGuest> guests;
    for (std::size_t guest = 0; guest < kGuests; ++guest) {
        guests.push_back({.id = 100 + guest, .spot = guest * 2, .leavesAt = leavesAt});
    }
    return guests;
}

std::size_t InTheCrowd(const SquareCrowd& crowd, double now) {
    std::size_t count = 0;
    for (std::size_t guest = 0; guest < kGuests; ++guest) {
        const auto figure = crowd.Where(100 + guest, now);
        count += figure && !figure->walking && Apart(figure->position, kPerformerSpot) < kPerformerRoomMeters ? 1U : 0U;
    }
    return count;
}

}  // namespace

TEST(SquareCrowd, NobodyJumpsWhenTheMusicStartsOrEnds) {
    SquareCrowd crowd;
    const std::vector<SquareGuest> guests = Guests(1000.0);
    std::map<std::uint64_t, glm::vec3> before;
    std::size_t most = 0;
    for (double now = 0.0; now < 20.0; now += kPicture) {
        std::optional<SquareMusic> music;
        if (now > 1.0 && now < 10.0) {
            music = {.performer = 105, .startedAt = 1.0};
        }
        crowd.Update(guests, {}, music, SquareCorner::SouthWest, now);
        for (const SquareGuest& guest : guests) {
            const auto figure = crowd.Where(guest.id, now);
            ASSERT_TRUE(figure);
            if (const auto last = before.find(guest.id); last != before.end()) {
                // 75 metres a minute.
                ASSERT_LT(glm::distance(last->second, figure->position), (75.0 * kPicture) + 0.3) << guest.id << " at " << now;
            }
            before[guest.id] = figure->position;
        }
        most = std::max(most, InTheCrowd(crowd, now));
        if (now > 9.0 && now < 9.0 + kPicture) {
            EXPECT_LT(Apart(crowd.Where(105, now)->position, kPerformerSpot), 0.01F);
        }
    }
    EXPECT_GT(most, kGuests / 2);
    EXPECT_LT(most, kGuests);
    // All are back at their own spots.
    for (const SquareGuest& guest : guests) {
        EXPECT_EQ(crowd.Where(guest.id, 20.0)->position, SquareSpots()[guest.spot].position);
    }
}

TEST(SquareCrowd, WhoLeavesGoesFromWhereItStands) {
    for (const double leaves : {1.3, 1.8, 5.0, 10.4}) {
        SquareCrowd crowd;
        std::vector<SquareGuest> guests = Guests(1000.0);
        for (double now = 0.0; now < leaves; now += kPicture) {
            std::optional<SquareMusic> music;
            if (now > 1.0 && now < 10.0) {
                music = {.performer = 105, .startedAt = 1.0};
            }
            crowd.Update(guests, {}, music, SquareCorner::SouthEast, now);
        }
        std::map<std::uint64_t, glm::vec3> stood;
        std::vector<SquareLeaver> leavers;
        for (const SquareGuest& guest : guests) {
            stood[guest.id] = crowd.Where(guest.id, leaves)->position;
            leavers.push_back({.id = guest.id, .leftAt = leaves});
        }
        crowd.Update({}, leavers, std::nullopt, SquareCorner::SouthEast, leaves + kPicture);
        std::size_t elsewhere = 0;
        for (const SquareGuest& guest : guests) {
            const std::vector<glm::vec3>* way = crowd.OutWay(guest.id);
            const glm::vec3 from = way != nullptr ? way->front() : SquareSpots()[guest.spot].position;
            EXPECT_LT(glm::distance(from, stood[guest.id]), 1e-3F) << guest.id << " at " << leaves;
            if (way != nullptr) {
                ++elsewhere;
                EXPECT_LT(Apart(way->back(), CornerPoint(SquareCorner::SouthEast)), 1e-3F);
            }
        }
        EXPECT_GT(elsewhere, 10U) << leaves;
        crowd.Update({}, {}, std::nullopt, SquareCorner::SouthEast, leaves + 1.0);
        EXPECT_EQ(crowd.OutWay(105), nullptr);
    }
}

TEST(SquareCrowd, WhoHasToGoSoonDoesNotSetOff) {
    SquareCrowd crowd;
    const std::vector<SquareGuest> guests = Guests(1.5);
    crowd.Update(guests, {}, std::nullopt, SquareCorner::SouthWest, 0.0);
    crowd.Update(guests, {}, SquareMusic{.performer = 1, .startedAt = 0.0}, SquareCorner::SouthWest, 0.5);
    for (const SquareGuest& guest : guests) {
        EXPECT_EQ(crowd.Where(guest.id, 1.4)->position, SquareSpots()[guest.spot].position);
    }
}

TEST(SquareCrowd, InALoadedGameTheCrowdIsAlreadyThere) {
    SquareCrowd crowd;
    crowd.Update(Guests(1000.0), {}, SquareMusic{.performer = 105, .startedAt = 400.0}, SquareCorner::SouthWest, 430.0);
    EXPECT_GT(InTheCrowd(crowd, 430.0), kGuests / 2);
    EXPECT_LT(Apart(crowd.Where(105, 430.0)->position, kPerformerSpot), 0.01F);
}

// A pause takes the picture's minute back a little.
TEST(SquareCrowd, APauseMovesNobody) {
    for (const double pause : {1.4, 2.0, 6.0, 10.5}) {
        SquareCrowd crowd;
        const std::vector<SquareGuest> guests = Guests(1000.0);
        const auto music = [](double now) {
            return now > 1.0 && now < 10.0 ? std::optional{SquareMusic{.performer = 105, .startedAt = 1.0}} : std::nullopt;
        };
        double now = 0.0;
        for (; now < pause; now += kPicture) {
            crowd.Update(guests, {}, music(now), SquareCorner::SouthWest, now);
        }
        std::map<std::uint64_t, glm::vec3> before;
        for (const SquareGuest& guest : guests) {
            before[guest.id] = crowd.Where(guest.id, now)->position;
        }
        for (const double back : {0.01, 0.4}) {
            crowd.Update(guests, {}, music(now), SquareCorner::SouthWest, now - back);
            for (const SquareGuest& guest : guests) {
                EXPECT_LT(glm::distance(before[guest.id], crowd.Where(guest.id, now - back)->position), (75.0 * back) + 0.3) << guest.id;
            }
        }
    }
}
