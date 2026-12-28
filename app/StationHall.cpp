// REQ-307
// See StationHall.hpp.

#include "StationHall.hpp"

#include "IntercityTrain.hpp"

#include <algorithm>
#include <string>
#include <utility>

#include <glm/ext/vector_float3.hpp>

namespace mechapunk {

namespace {

using glm::vec3;

// City Hall's panels and red across the square (Paint in KitLook.cpp).
constexpr vec3 kPanel{0.125F, 0.165F, 0.215F};
constexpr vec3 kSteel{0.19F, 0.24F, 0.295F};
constexpr vec3 kRoof{0.07F, 0.09F, 0.115F};
constexpr vec3 kRed{0.5F, 0.085F, 0.065F};
constexpr vec3 kRedLight{1.0F, 0.14F, 0.09F};
constexpr vec3 kRedGlow{1.7F, 0.18F, 0.1F};
constexpr vec3 kWarm{0.95F, 0.78F, 0.48F};
constexpr vec3 kStone{0.27F, 0.26F, 0.25F};
constexpr vec3 kPaleStone{0.36F, 0.35F, 0.33F};
constexpr vec3 kAmber{1.0F, 0.6F, 0.12F};
constexpr vec3 kDark{0.025F, 0.028F, 0.032F};
constexpr vec3 kGlass{0.3F, 0.42F, 0.5F};
constexpr vec3 kRail{0.42F, 0.42F, 0.44F};

ObjectDraw LookOf(StationPiece piece) {
    ObjectDraw draw{.mesh = std::string{"models/centre/"} + StationPieceName(piece),
                    .transform = {.position = vec3(0.0F), .rotationDegrees = vec3(0.0F), .scale = vec3(1.0F)}};
    const auto paint = [&](vec3 color, Finish finish, Pattern pattern = Pattern::None) {
        draw.color = color;
        draw.finish = finish;
        draw.pattern = pattern;
    };
    switch (piece) {
        case StationPiece::Ribs:
        case StationPiece::Bars:
        case StationPiece::Front:
        case StationPiece::Rear: paint(kSteel, Finish::Satin); break;
        case StationPiece::Roof: paint(kRoof, Finish::Metal); break;
        case StationPiece::Walls:
        case StationPiece::Canopy: paint(kPanel, Finish::Matte); break;
        case StationPiece::Glass:
        case StationPiece::FrontGlass:
        case StationPiece::RearGlass:
        case StationPiece::WallGlass:
            paint(kGlass, Finish::Gloss);
            draw.glass = true;
            draw.opacity = kGlassOpacity;
            draw.glow = kWarm * 0.45F;  // The lit hall behind it.
            break;
        case StationPiece::Lights:
            paint(kWarm, Finish::Gloss);
            draw.glow = kWarm * 2.6F;
            break;
        case StationPiece::Sign:
            paint(kWarm, Finish::Gloss);
            draw.glow = kWarm * 2.2F;
            break;
        case StationPiece::Line:
            paint(kRedLight, Finish::Gloss);
            draw.glow = kRedGlow;
            break;
        case StationPiece::Platforms:
        case StationPiece::Deck: paint(kPaleStone, Finish::Matte, Pattern::Concrete); break;
        case StationPiece::Stairs: paint(kPaleStone, Finish::Satin); break;
        case StationPiece::Floor: paint(kStone, Finish::Satin, Pattern::Paving); break;
        case StationPiece::Edges: paint(vec3(0.85F), Finish::Matte); break;
        case StationPiece::Carpet: paint(kRed, Finish::Matte); break;
        case StationPiece::Rails: paint(kRail, Finish::Metal); break;
        case StationPiece::Board: paint(kDark, Finish::Satin); break;
        case StationPiece::BoardLines:
            paint(kAmber, Finish::Gloss);
            draw.glow = kAmber * 1.6F;
            break;
        case StationPiece::Count: break;
    }
    return draw;
}

void AddTrack(float x, std::vector<ObjectDraw>& draws) {
    const auto add = [&](const char* mesh, vec3 at, vec3 color, Finish finish) {
        draws.push_back({.mesh = mesh,
                         .transform = {.position = at, .rotationDegrees = vec3(0.0F), .scale = vec3(1.0F)},
                         .color = color,
                         .finish = finish});
    };
    // From the wall under the platforms' heads.
    constexpr float kFrom = kStationPlatformFrom + 1.0F;
    // Pieces of 2 m, stretched to fill the way evenly.
    constexpr int kPieces = 40;
    constexpr float kPiece = (kStationPlatformTo - kFrom) / static_cast<float>(kPieces);
    for (int piece = 0; piece < kPieces; ++piece) {
        add("models/metro/metro_viaduct", {x, kStationTrackMeters, kFrom + ((static_cast<float>(piece) + 0.5F) * kPiece)},
            kStone, Finish::Matte);
        draws.back().transform.scale.z = kPiece * 0.5F;
    }
    for (float z = kFrom + 0.5F; z < kStationPlatformTo; z += 1.0F) {
        for (const float side : {-0.72F, 0.72F}) {
            add("models/metro/metro_rail", {x + side, kStationTrackMeters, z}, kRail, Finish::Metal);
        }
    }
    // The buffers at its end.
    for (const float side : {-0.72F, 0.72F}) {
        add("", {x + side, kStationTrackMeters + 0.45F, kFrom + 0.2F}, kRed, Finish::Satin);
        draws.back().transform.scale = {0.4F, 0.4F, 0.5F};
    }
}

// The landing of the stairs, and where they reach the hall's floor.
constexpr float kLanding = 5.55F;
constexpr float kStairsFoot = -46.0F;

// Those who come off together keep beside each other: -1, 0 or 1.
float LaneOf(std::uint32_t place) { return static_cast<float>(place % 3U) - 1.0F; }

float StairsX(float side, float lane) { return side * (3.0F + (0.9F * lane)); }

}  // namespace

const char* StationPieceName(StationPiece piece) {
    switch (piece) {
        case StationPiece::Ribs: return "station_ribs";
        case StationPiece::Bars: return "station_bars";
        case StationPiece::Glass: return "station_glass";
        case StationPiece::Roof: return "station_roof";
        case StationPiece::Lights: return "station_lights";
        case StationPiece::Front: return "station_front";
        case StationPiece::FrontGlass: return "station_front_glass";
        case StationPiece::Rear: return "station_rear";
        case StationPiece::RearGlass: return "station_rear_glass";
        case StationPiece::Walls: return "station_walls";
        case StationPiece::WallGlass: return "station_wall_glass";
        case StationPiece::Canopy: return "station_canopy";
        case StationPiece::Sign: return "station_sign";
        case StationPiece::Line: return "station_line";
        case StationPiece::Platforms: return "station_platforms";
        case StationPiece::Edges: return "station_edges";
        case StationPiece::Deck: return "station_deck";
        case StationPiece::Stairs: return "station_stairs";
        case StationPiece::Carpet: return "station_carpet";
        case StationPiece::Rails: return "station_rails";
        case StationPiece::Board: return "station_board";
        case StationPiece::BoardLines: return "station_board_lines";
        case StationPiece::Floor: return "station_floor";
        case StationPiece::Count: break;
    }
    return "";
}

namespace {

IntercityPoses TrainAtPlatform(std::uint32_t platform) {
    const float side = platform == 0 ? 1.0F : -1.0F;
    return PosesOnStraight({side * std::abs(kStationTracks[0]), kStationTrackMeters, kStationTrainZ}, {0.0F, 0.0F, -1.0F});
}

}  // namespace

IntercitySeat SeatAtPlatform(std::uint32_t platform, std::uint32_t car, std::uint32_t place) {
    return SeatOf(TrainAtPlatform(platform).at(car), car, place);
}

std::vector<vec3> AlightWay(std::uint32_t platform, std::uint32_t car, std::uint32_t place, std::uint32_t door) {
    const float side = platform == 0 ? 1.0F : -1.0F;
    const float lane = LaneOf(place);
    const IntercityPoses cars = TrainAtPlatform(platform);
    std::vector<vec3> way = WayOffTrain(cars.at(car), car, place, door, {-side, 0.0F, 0.0F});
    // Along the platform between the tracks, over the deck at its head, and
    // down: the flight on this side, the landing, and the wide flight.
    const float platformX = side * (2.3F + (0.45F * lane));
    const float deckZ = -28.6F + (0.8F * lane);
    const float wingX = side * (22.0F + lane);
    const float flightZ = -35.0F + (0.9F * lane);
    way.emplace_back(platformX, kStationPlatformMeters, way.back().z);
    way.emplace_back(platformX, kStationPlatformMeters, deckZ);
    way.emplace_back(wingX, kStationPlatformMeters, deckZ);
    way.emplace_back(wingX, kStationPlatformMeters, flightZ);
    way.emplace_back(side * 19.5F, kStationPlatformMeters, flightZ);
    way.emplace_back(side * 5.0F, kLanding, flightZ);
    const float stairsX = StairsX(side, lane);
    way.emplace_back(stairsX, kLanding, flightZ);
    way.emplace_back(stairsX, kLanding, -37.0F);
    way.emplace_back(stairsX, 0.0F, kStairsFoot);
    return way;
}

std::vector<vec3> HallWay(std::uint32_t platform, std::uint32_t place) {
    const float side = platform == 0 ? 1.0F : -1.0F;
    const float lane = LaneOf(place);
    const float doorX = side * (8.0F + lane);
    return {{StairsX(side, lane), 0.0F, kStairsFoot}, {doorX, 0.0F, -50.0F}, {doorX, 0.0F, -56.0F}};
}

bool OfTheVault(const ObjectDraw& draw) {
    return std::ranges::any_of(std::array{StationPiece::Glass, StationPiece::Bars, StationPiece::Roof}, [&](StationPiece piece) {
        return draw.mesh == std::string{"models/centre/"} + StationPieceName(piece);
    });
}

std::vector<ObjectDraw> StationHallDraws(bool open) {
    std::vector<ObjectDraw> draws;
    for (std::size_t index = 0; index < kStationPieces; ++index) {
        ObjectDraw draw = LookOf(static_cast<StationPiece>(index));
        if (!open || !OfTheVault(draw)) {
            draws.push_back(std::move(draw));
        }
    }
    for (const float x : kStationTracks) {
        AddTrack(x, draws);
    }
    return draws;
}

}  // namespace mechapunk
