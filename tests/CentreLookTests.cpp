// REQ-303
// The central square as it is drawn (CentreLook.hpp).

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <sstream>
#include <string>
#include <set>
#include <vector>

#include <glm/geometric.hpp>
#include <glm/trigonometric.hpp>

#include "CentreLook.hpp"
#include "ParkPlan.hpp"
#include "mechapunk/sim/Centre.hpp"
#include "mechapunk/sim/World.hpp"

using namespace mechapunk;

namespace {

constexpr float kHalfLot = static_cast<float>(sim::kSquareLotMeters) * 0.5F;

// How far a prop reaches from its middle, whichever way it is turned.
float ReachOf(PropKind kind) {
    switch (kind) {
        case PropKind::Tree: return 1.3F;
        case PropKind::Bench: return 0.85F;
        default: return 0.2F;  // A lamp's foot.
    }
}

std::vector<ParkProp> OfKind(PropKind kind) {
    std::vector<ParkProp> found;
    std::ranges::copy_if(ShapeOfSquare().props, std::back_inserter(found),
                         [&](const ParkProp& prop) { return prop.kind == kind; });
    return found;
}

// How far the monument's models reach from the middle, as they are exported.
float MonumentReach() {
    float reach = 0.0F;
    for (const CentrePiece piece : {CentrePiece::MonumentPlinth, CentrePiece::MonumentFigure}) {
        std::ifstream in(std::filesystem::path{MECHAPUNK_MODEL_DIR} / "centre" /
                         (std::string{CentrePieceName(piece)} + ".obj"));
        for (std::string line; std::getline(in, line);) {
            std::istringstream words(line);
            std::string kind;
            float x = 0.0F;
            float y = 0.0F;
            float z = 0.0F;
            if (words >> kind && kind == "v" && words >> x >> y >> z) {
                reach = std::max({reach, std::abs(x), std::abs(z)});
            }
        }
    }
    return reach;
}

float Apart(glm::vec3 a, glm::vec3 b) { return std::hypot(a.x - b.x, a.z - b.z); }

}  // namespace

TEST(CentreLook, EverythingLiesInsideTheLot) {
    const SquareShape& square = ShapeOfSquare();
    ASSERT_GT(square.slabs.size(), 1U);
    // The first slab paves the lot and the margin round it, up to the pavements.
    EXPECT_EQ(square.slabs.front().size.x, static_cast<float>(sim::kSquareLotMeters + (2 * sim::kLotMarginMeters)));
    for (std::size_t slab = 1; slab < square.slabs.size(); ++slab) {
        EXPECT_LE(std::abs(square.slabs[slab].middle.x) + (square.slabs[slab].size.x * 0.5F), kHalfLot) << slab;
        EXPECT_LE(std::abs(square.slabs[slab].middle.z) + (square.slabs[slab].size.z * 0.5F), kHalfLot) << slab;
    }
    for (const ParkProp& prop : square.props) {
        EXPECT_LE(std::abs(prop.offset.x) + ReachOf(prop.kind), kHalfLot);
        EXPECT_LE(std::abs(prop.offset.z) + ReachOf(prop.kind), kHalfLot);
    }
}

TEST(CentreLook, EverythingStandsOnTheHighestPavingUnderIt) {
    const SquareShape& square = ShapeOfSquare();
    const auto top = [&](glm::vec3 at) {
        float highest = 0.0F;
        for (const SquareSlab& slab : square.slabs) {
            if (std::abs(at.x - slab.middle.x) <= slab.size.x * 0.5F &&
                std::abs(at.z - slab.middle.z) <= slab.size.z * 0.5F) {
                highest = std::max(highest, slab.size.y);
            }
        }
        return highest;
    };
    for (const ParkProp& prop : square.props) {
        EXPECT_GT(prop.offset.y, 0.0F);
        EXPECT_EQ(prop.offset.y, top(prop.offset));
    }
    for (const SquareSeat& seat : SquareSeats()) {
        EXPECT_EQ(seat.position.y, top(seat.position));
    }
}

TEST(CentreLook, NothingStandsOnAnotherOrInTheWay) {
    const float monument = MonumentReach();
    ASSERT_GT(monument, 1.0F);
    EXPECT_LT(monument, kHalfLot);
    EXPECT_GT(Apart(kPerformerSpot, {}), monument + kPerformerRoomMeters);
    const std::vector<ParkProp>& props = ShapeOfSquare().props;
    for (std::size_t one = 0; one < props.size(); ++one) {
        const float reach = ReachOf(props[one].kind);
        for (std::size_t two = one + 1; two < props.size(); ++two) {
            EXPECT_GT(Apart(props[one].offset, props[two].offset), reach + ReachOf(props[two].kind))
                << one << " and " << two;
        }
        EXPECT_GT(std::max(std::abs(props[one].offset.x), std::abs(props[one].offset.z)), monument + reach) << one;
        EXPECT_GT(Apart(props[one].offset, kPerformerSpot), kPerformerRoomMeters + reach) << one;
        EXPECT_FALSE(props[one].offset.x - reach < kMetroExitX && props[one].offset.z + reach > kMetroExitZ) << one;
    }
    // Only trees stand in the beds.
    for (const SquareSlab& slab : ShapeOfSquare().slabs) {
        if (slab.pattern != Pattern::Concrete) {
            continue;
        }
        EXPECT_FALSE(slab.middle.x - (slab.size.x * 0.5F) < kMetroExitX &&
                     slab.middle.z + (slab.size.z * 0.5F) > kMetroExitZ);
        for (const ParkProp& prop : props) {
            const bool inside =
                std::abs(prop.offset.x - slab.middle.x) < (slab.size.x * 0.5F) + 0.3F &&
                std::abs(prop.offset.z - slab.middle.z) < (slab.size.z * 0.5F) + 0.3F;
            EXPECT_TRUE(!inside || prop.kind == PropKind::Tree);
        }
    }
}

TEST(CentreLook, EveryBenchHasTwoSeats) {
    const std::vector<ParkProp> benches = OfKind(PropKind::Bench);
    ASSERT_EQ(benches.size(), 20U);
    const std::vector<SquareSeat>& seats = SquareSeats();
    ASSERT_EQ(seats.size(), benches.size() * 2);
    for (std::size_t seat = 0; seat < seats.size(); ++seat) {
        const ParkProp& bench = benches[seat / 2];
        EXPECT_NEAR(Apart(seats[seat].position, bench.offset), 0.4F, 1e-4F);
        EXPECT_EQ(seats[seat].yawDegrees, bench.yawDegrees);
        // Along the bench, not before or behind it.
        const float yaw = glm::radians(bench.yawDegrees);
        const glm::vec3 looks{std::sin(yaw), 0.0F, std::cos(yaw)};
        EXPECT_NEAR(glm::dot(seats[seat].position - bench.offset, looks), 0.0F, 1e-4F);
    }
}

TEST(CentreLook, TheModelsAreExported) {
    for (std::size_t piece = 0; piece < kCentrePieces; ++piece) {
        const std::string name = CentrePieceName(static_cast<CentrePiece>(piece));
        EXPECT_TRUE(std::filesystem::exists(std::filesystem::path{MECHAPUNK_MODEL_DIR} / "centre" / (name + ".obj")))
            << name << ": run python scripts/export_forma.py";
    }
    EXPECT_EQ(MonumentDraws().size(), 2U);
}

// The parks keep off the square and the other land of the centre.
TEST(CentreLook, NoParkStandsOnTheCentresLand) {
    const sim::World world = sim::World::Generate({.seed = 1, .robots = 1000});
    const sim::City& city = world.State().city;
    ASSERT_TRUE(city.centre.has_value());
    ParkPlan plan;
    std::size_t parks = 0;
    for (const ParkPlan::Square& square : plan.Update(city)) {
        for (const ParkLot& park : plan.In(square)) {
            ++parks;
            for (const sim::LandRect& kept : sim::CentreLand(city)) {
                EXPECT_FALSE(sim::Overlaps(park.lot, kept));
            }
        }
    }
    EXPECT_GT(parks, 0U);
}

// REQ-306
TEST(CentreLook, TheHandsShowTheTime) {
    const auto expect = [](double minute, float hour, float past) {
        EXPECT_NEAR(HandsAt(minute).hourDegrees, hour, 1e-3F) << minute;
        EXPECT_NEAR(HandsAt(minute).minuteDegrees, past, 1e-3F) << minute;
    };
    expect(0.0, 0.0F, 0.0F);
    expect(180.0, 90.0F, 0.0F);
    expect((9.0 * 60.0) + 45.0, 292.5F, 270.0F);
    expect((15.0 * 60.0) + 30.0, 105.0F, 180.0F);
    expect((23.0 * 60.0) + 59.0, 359.5F, 354.0F);
}

// The rim's model has a bar at every hour and none between them.
// REQ-306
TEST(CentreLook, TheRimMarksTheHours) {
    std::ifstream in(std::filesystem::path{MECHAPUNK_MODEL_DIR} / "centre" /
                     (std::string{CentrePieceName(CentrePiece::ClockRim)} + ".obj"));
    std::vector<int> corners(12);
    for (std::string line; std::getline(in, line);) {
        std::istringstream words(line);
        std::string kind;
        glm::vec3 at{0.0F};
        if (!(words >> kind && kind == "v" && words >> at.x >> at.y >> at.z)) {
            continue;
        }
        const float out = std::hypot(at.x, at.y);
        if (out < 4.0F || out > 6.6F) {
            continue;  // The boss, or the ring.
        }
        const float hour = (glm::degrees(std::atan2(at.x, at.y)) + 360.0F) / 30.0F;
        EXPECT_NEAR(hour, std::round(hour), 0.2F);
        ++corners.at(static_cast<std::size_t>(std::lround(hour)) % 12);
    }
    for (std::size_t hour = 0; hour < corners.size(); ++hour) {
        EXPECT_GE(corners[hour], 4) << hour;
    }
}

// Seen from outside, three o'clock points to the right on every side.
// REQ-306
TEST(CentreLook, EveryFaceIsReadFromOutside) {
    const std::vector<ObjectDraw> faces = ClockFaceDraws();
    const std::vector<ObjectDraw> hands = ClockHandDraws(180.0);
    ASSERT_EQ(faces.size(), 8U);
    ASSERT_EQ(hands.size(), 8U);
    glm::vec3 sum{0.0F};
    for (std::size_t side = 0; side < 4; ++side) {
        const Transform& face = faces[side * 2].transform;
        const glm::vec3 out = glm::vec3(face.RotationMatrix() * glm::vec4(0.0F, 0.0F, 1.0F, 0.0F));
        sum += out;
        // It hangs on the wall it looks away from.
        const float wall = ClockWallMeters(glm::round(out));
        EXPECT_NEAR(glm::dot(face.position, out), wall, 1e-3F);
        EXPECT_EQ(face.position.y, kClockHeightMeters);
        const glm::vec3 right = glm::cross(glm::vec3(0.0F, 1.0F, 0.0F), out);
        const auto points = [](const ObjectDraw& hand) {
            return glm::vec3(hand.transform.RotationMatrix() * glm::vec4(0.0F, 1.0F, 0.0F, 0.0F));
        };
        const ObjectDraw& hour = hands[side * 2];
        const ObjectDraw& minute = hands[(side * 2) + 1];
        EXPECT_NEAR(glm::dot(points(hour), right), 1.0F, 1e-3F) << side;
        EXPECT_NEAR(points(minute).y, 1.0F, 1e-3F) << side;
        EXPECT_LT(hour.transform.scale.y, minute.transform.scale.y);
        // Before the face, the minute hand before the hour hand.
        EXPECT_GT(glm::dot(hour.transform.position, out), wall + 0.46F);
        EXPECT_GT(glm::dot(minute.transform.position, out), glm::dot(hour.transform.position, out) + 0.12F);
        EXPECT_LT(glm::dot(minute.transform.position, out), wall + kClockDepthMeters);
        // Lit in the dark, with dark hands on it.
        EXPECT_GT(faces[side * 2].glow.g, 0.5F);
        EXPECT_EQ(hour.glow, glm::vec3(0.0F));
        EXPECT_LT(hour.color.g, 0.1F);
    }
    EXPECT_NEAR(glm::length(sum), 0.0F, 1e-3F) << "two faces on one side";
}

// Each face, and the emblem, hangs on a wall as wide as itself, and nothing of the
// building stands before it.
// REQ-306
TEST(CentreLook, NothingHidesTheClockOrTheEmblem) {
    const KitParams params = DefaultsOf(LabStyle::CityHall);
    const std::vector<KitPiece> pieces = GenerateBuilding(params);
    struct Sign {
        glm::vec3 at;
        glm::vec3 out;
        float reach;
    };
    std::vector<Sign> signs{{EmblemDraw().transform.position, {0.0F, 0.0F, 1.0F}, 5.8F}};
    const std::vector<ObjectDraw> faces = ClockFaceDraws();
    for (std::size_t face = 0; face < faces.size(); face += 2) {
        const glm::vec3 at = faces[face].transform.position;
        const glm::vec3 out = std::abs(at.x) > 1.0F ? glm::vec3{std::copysign(1.0F, at.x), 0.0F, 0.0F}
                                                    : glm::vec3{0.0F, 0.0F, std::copysign(1.0F, at.z)};
        signs.push_back({at, out, kClockRadiusMeters});
    }
    ASSERT_EQ(signs.size(), 5U);
    for (const Sign& sign : signs) {
        const bool alongX = sign.out.x == 0.0F;  // The wall runs along x.
        const float wall = glm::dot(sign.at, sign.out);
        bool hangs = false;
        std::set<mechapunk::Paint> behind;  // Two in one plane would flicker.
        for (const KitPiece& piece : pieces) {
            const float reach = std::max(glm::dot(piece.minimum, sign.out), glm::dot(piece.maximum, sign.out));
            const float from = (alongX ? piece.minimum.x : piece.minimum.z) - (alongX ? sign.at.x : sign.at.z);
            const float to = (alongX ? piece.maximum.x : piece.maximum.z) - (alongX ? sign.at.x : sign.at.z);
            const float low = piece.minimum.y - sign.at.y;
            const float high = piece.maximum.y - sign.at.y;
            hangs = hangs || (std::abs(reach - wall) < 0.01F && low < 0.0F && high > 0.0F && from <= -sign.reach &&
                              to >= sign.reach);
            const bool over = from < sign.reach && to > -sign.reach && low < sign.reach && high > -sign.reach;
            if (over && std::abs(reach - wall) < 0.01F) {
                behind.insert(piece.paint);
            }
            EXPECT_FALSE(over && reach > wall + 0.05F)
                << "a piece on floor " << piece.floor << " before the sign at " << sign.at.x << ", " << sign.at.z;
        }
        EXPECT_EQ(behind.size(), 1U) << "the wall behind the sign at " << sign.at.x << ", " << sign.at.z;
        EXPECT_TRUE(hangs) << "no wall behind the sign at " << sign.at.x << ", " << sign.at.z;
    }
}

TEST(CentreLook, TheSquareStaysAsItIsWhenChosen) {
    const sim::World world = sim::World::Generate({.seed = 1, .robots = 500});
    const sim::City& city = world.State().city;
    ASSERT_TRUE(city.centre);
    EXPECT_FALSE(OpenedUp(city, city.centre->square).IsValid());
    EXPECT_EQ(OpenedUp(city, city.centre->cityHall), city.centre->cityHall);
    EXPECT_EQ(OpenedUp(city, city.centre->station), city.centre->station);
    EXPECT_FALSE(OpenedUp(city, {}).IsValid());
}
