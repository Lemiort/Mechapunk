// REQ-308
// The part of the building trial that takes pictures of the civic centre: the
// station with a train at its platform and on its way, and the tunnel mouth.

#include <cmath>
#include <format>

#include <glm/geometric.hpp>

#include "Stage.hpp"

namespace mechapunk::trial {

using glm::vec3;

void ShowCentre(Stage& stage) {
    const sim::City& city = stage.host_->City();
    if (!city.centre || !city.intercity) {
        return;
    }
    const sim::LandRect& strip = city.centre->strip;
    const float x = static_cast<float>(strip.x0 + strip.x1) * 0.5F;
    const float square = static_cast<float>(city.nodes[city.centre->corners[0].value].z) + 67.0F;
    const float station = square + 134.0F;
    struct Look {
        const char* name;
        vec3 from;
        vec3 at;
        double tick;  // The minute of the day the trains are drawn at.
        bool open{false};  // With the station, or the square, chosen.
    };
    // In meters, x east and z south.
    const Look looks[]{
        {"square", {x + 30.0F, 45.0F, square - 40.0F}, {x, 20.0F, station - 30.0F}, 430.0},
        {"centre", {x + 330.0F, 260.0F, square - 260.0F}, {x, 20.0F, square + 90.0F}, 430.0},
        {"behind", {x + 90.0F, 60.0F, station + 190.0F}, {x, 18.0F, station + 60.0F}, 418.9},
        {"switch", {x + 6.0F, 62.0F, station + 60.0F}, {x, 14.0F, station + 175.0F}, 441.0},
        {"hall", {x, 24.0F, station - 28.0F}, {x, 16.0F, station + 40.0F}, 430.0},
        {"entrance", {x + 12.0F, 5.0F, station - 52.0F}, {x - 3.0F, 9.0F, station - 20.0F}, 430.0},
        {"open", {x + 60.0F, 119.0F, station + 45.0F}, {x, 1.0F, station}, 430.0, true},
        {"far", {x + 420.0F, 330.0F, station + 160.0F}, {x, 10.0F, station + 330.0F}, 419.0},
        {"mouth", {x - 70.0F, 40.0F, station + 330.0F}, {x, 14.0F, station + 480.0F}, 418.15},
    };
    // REQ-310: a city saved as a train comes in shows its newcomers only.
    const double now = stage.host_->RenderTick();
    const double minute = std::fmod(now, static_cast<double>(sim::kMinutesPerDay));
    if (minute > 417.0 && minute < 426.0) {
        const Look arrivals[]{
            {"seats", {x + 2.4F, 16.2F, station + 4.0F}, {x + 5.0F, 15.6F, station - 4.0F}, now},
            {"doors", {x + 1.0F, 16.6F, station - 14.0F}, {x + 4.0F, 15.6F, station + 2.0F}, now + 0.5},
            {"platform", {x, 18.0F, station - 27.0F}, {x + 2.0F, 15.0F, station - 5.0F}, now + 0.7},
            {"stairs", {x - 9.0F, 7.0F, station - 50.0F}, {x + 9.0F, 8.0F, station - 34.0F}, now + 0.4},
        };
        for (const Look& look : arrivals) {
            const vec3 way = glm::normalize(look.at - look.from);
            const Camera camera(kWidth, kHeight, 50.0F, 0.02F, 500.0F, look.from * kScale, way, {0.0F, 1.0F, 0.0F});
            stage.tick_ = look.tick;
            for (int frame = 0; frame < 8; ++frame) {
                stage.Frame(Draw::Levels, camera, kNoon, look.at * kScale);
            }
            stage.Shot(std::format("centre-{}-{}", look.name, static_cast<int>(minute)));
        }
        stage.tick_.reset();
        return;
    }
    // REQ-315: the metro below the centre. The interchange is the square's
    // south-west corner; the ramp east-west comes up in the block west of it.
    const float cornerX = static_cast<float>(city.nodes[city.centre->interchange.value].x);
    const float cornerZ = static_cast<float>(city.nodes[city.centre->interchange.value].z);
    const Look below[]{
        {"ramp", {cornerX - 40.0F, 22.0F, cornerZ + 32.0F}, {cornerX - 88.0F, 0.0F, cornerZ}, now},
        {"ramp-along", {cornerX - 150.0F, 13.0F, cornerZ + 9.0F}, {cornerX - 70.0F, -3.0F, cornerZ}, now},
        {"ramp-far", {cornerX - 10.0F, 75.0F, cornerZ + 110.0F}, {cornerX - 85.0F, 0.0F, cornerZ}, now},
        {"ways", {cornerX + 38.0F, 9.0F, cornerZ - 8.0F}, {cornerX + 14.0F, 0.0F, cornerZ + 1.0F}, now},
        {"both", {cornerX + 7.0F, 46.0F, cornerZ + 10.0F}, {cornerX, -9.0F, cornerZ}, now, true},
        {"lower", {cornerX + 5.4F, -10.6F, cornerZ + 12.5F}, {cornerX - 1.0F, -13.0F, cornerZ - 6.0F}, now, true},
        {"shut", {cornerX + 34.0F, 38.0F, cornerZ + 34.0F}, {cornerX, 0.0F, cornerZ}, now},
        {"below", {cornerX + 9.0F, 26.0F, cornerZ + 9.0F}, {cornerX, -6.0F, cornerZ}, now, true},
        {"below-top", {cornerX + 1.0F, 42.0F, cornerZ + 6.0F}, {cornerX, -8.0F, cornerZ}, now, true},
        {"platform", {cornerX + 11.0F, -4.6F, cornerZ + 5.2F}, {cornerX - 8.0F, -6.6F, cornerZ - 1.0F}, now, true},
    };
    for (const Look& look : below) {
        const vec3 way = glm::normalize(look.at - look.from);
        const Camera camera(kWidth, kHeight, 50.0F, 0.02F, 500.0F, look.from * kScale, way, {0.0F, 1.0F, 0.0F});
        stage.station_ = UINT32_MAX;
        for (std::uint32_t index = 0; look.open && index < city.stations.size(); ++index) {
            if (city.stations[index].node == city.centre->interchange) {
                stage.station_ = index;
            }
        }
        for (const bool night : {false, true}) {
            for (int frame = 0; frame < 8; ++frame) {
                stage.Frame(Draw::Levels, camera, night ? kNight : kNoon, look.at * kScale);
            }
            stage.Shot(std::format("centre-{}-{}", look.name, night ? "night" : "noon"));
        }
    }
    stage.station_ = UINT32_MAX;
    stage.leave_ = {};
    // REQ-311: the square's visitors, as the save left them.
    const Look visitors[]{
        {"visitors", {x + 34.0F, 24.0F, square + 46.0F}, {x, 0.0F, square}, now},
        {"chosen", {x + 34.0F, 24.0F, square + 46.0F}, {x, 0.0F, square}, now, true},
        {"talking", {x + 14.0F, 5.0F, square + 24.0F}, {x - 4.0F, 0.5F, square + 8.0F}, now},
        {"benches", {x - 24.0F, 4.0F, square - 8.0F}, {x - 38.0F, 0.5F, square - 22.0F}, now},
        {"above", {x + 1.0F, 125.0F, square + 1.0F}, {x, 0.0F, square}, now},
        {"monument", {x + 13.0F, 2.5F, square + 24.0F}, {x, 9.0F, square}, now},
        {"monument-back", {x - 15.0F, 3.0F, square - 22.0F}, {x, 9.0F, square}, now},
        // REQ-313: the crowd, when the save has music.
        {"music", {x + 11.0F, 6.0F, square + 48.0F}, {x, 0.5F, square + 30.0F}, now},
        {"performer", {x + 4.0F, 2.6F, square + 33.5F}, {x, 1.0F, square + 30.0F}, now},
        {"crowd", {x + 1.0F, 32.0F, square + 47.0F}, {x, 0.0F, square + 30.0F}, now},
    };
    for (const Look& look : visitors) {
        stage.open_ = look.open ? city.centre->square : sim::EntityId{};
        const vec3 way = glm::normalize(look.at - look.from);
        const Camera camera(kWidth, kHeight, 50.0F, 0.02F, 500.0F, look.from * kScale, way, {0.0F, 1.0F, 0.0F});
        for (const bool night : {false, true}) {
            for (int frame = 0; frame < 8; ++frame) {
                stage.Frame(Draw::Levels, camera, night ? kNight : kNoon, look.at * kScale);
            }
            stage.Shot(std::format("centre-{}-{}", look.name, night ? "night" : "noon"));
        }
    }
    stage.leave_ = {.robots = true};
    for (const Look& look : looks) {
        const vec3 way = glm::normalize(look.at - look.from);
        const Camera camera(kWidth, kHeight, 50.0F, 0.02F, 500.0F, look.from * kScale, way, {0.0F, 1.0F, 0.0F});
        stage.tick_ = look.tick;
        stage.open_ = look.open ? city.centre->station : sim::EntityId{};
        for (const bool night : {false, true}) {
            for (int frame = 0; frame < 8; ++frame) {
                stage.Frame(Draw::Levels, camera, night ? kNight : kNoon, look.at * kScale);
            }
            stage.Shot(std::format("centre-{}-{}", look.name, night ? "night" : "noon"));
        }
    }
    stage.tick_.reset();
    stage.open_ = {};
    stage.leave_ = {};
}

}  // namespace mechapunk::trial
