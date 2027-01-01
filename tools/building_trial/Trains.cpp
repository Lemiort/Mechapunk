// REQ-342
// The part of the building trial that clicks on metro cars through a day, sees
// that a car never leaps to the other end of its train, and takes pictures of
// one that is selected.

#include <algorithm>
#include <array>
#include <cstdint>
#include <format>
#include <print>

#include <glm/geometric.hpp>

#include "Stage.hpp"

namespace mechapunk::trial {

using glm::vec3;

namespace {

constexpr float kMeter = CityView::kUnitsPerMeter;

// The farthest any car of the city moves within one step of a day.
void WatchForLeaps(const Stage& stage) {
    constexpr double kStep = 0.005;
    const auto& lines = stage.city_->Transit().Lines();
    for (std::uint32_t line = 0; line < lines.size(); ++line) {
        float farthest = 0.0F;
        double when = 0.0;
        for (std::uint32_t train = 0; train < lines[line].trains; ++train) {
            const TrainCar car{.line = line, .train = train};
            vec3 last = *stage.city_->TrainPosition(car, 0.0);
            for (double tick = kStep; tick < 1440.0; tick += kStep) {
                const vec3 now = *stage.city_->TrainPosition(car, tick);
                if (const float moved = glm::distance(now, last) / kMeter; moved > farthest) {
                    farthest = moved;
                    when = tick;
                }
                last = now;
            }
        }
        std::println("cars: line {} moves at most {:.1f} m in {} min, at {:.2f}", line, farthest, kStep, when);
    }
}

}  // namespace

void ShowTrains(Stage& stage) {
    WatchForLeaps(stage);
    const auto& lines = stage.city_->Transit().Lines();
    const Camera above(kWidth, kHeight, 50.0F, 0.02F, 500.0F, {0.0F, 40.0F, 0.0F}, {0.0F, -1.0F, 0.01F},
                       {0.0F, 1.0F, 0.0F});
    int clicks = 0;
    int met = 0;
    int buried = 0;  // Cars under the street, and those of them a click met.
    int dugUp = 0;
    std::array<int, 4> other{};  // A robot, another car, a building or room, nothing.
    std::array<int, 4> shownOf{};
    for (double tick = 245.0; tick < 1500.0; tick += 97.3) {
        stage.tick_ = tick;
        stage.Frame(Draw::Levels, above, kNoon, {});
        for (std::uint32_t line = 0; line < lines.size(); ++line) {
            for (std::uint32_t index = 0; index < lines[line].trains * 2; ++index) {
                const TrainCar car{.line = line, .train = index / 2, .car = index % 2};
                const vec3 at = *stage.city_->TrainPosition(car, tick) + vec3{0.0F, 2.0F * kMeter, 0.0F};
                const vec3 way = glm::normalize(vec3{0.2F, -1.0F, 0.15F});
                const auto pick = stage.city_->PickAt({.origin = at - (way * 20.0F), .direction = way});
                if (at.y < 0.0F) {
                    ++buried;
                    dugUp += pick && pick->car ? 1 : 0;
                    continue;
                }
                ++clicks;
                if (pick && pick->car == car) {
                    ++met;
                    continue;
                }
                const std::size_t kind = !pick ? 3 : pick->robot.IsValid() ? 0 : pick->car ? 1 : 2;
                ++other.at(kind);
                if (shownOf.at(kind)++ < 3) {
                    std::println("  missed line {} train {} car {} at {:.1f}, kind {}, {:.1f} m up", line, car.train,
                                 car.car, tick, kind, at.y / kMeter);
                }
            }
        }
    }
    std::println("cars: {} in the tunnel, {} met from above it", buried, dugUp);
    std::println("cars: {} clicks, {} met their car; {} robots, {} other cars, {} buildings, {} nothing", clicks, met,
                 other[0], other[1], other[2], other[3]);
    // Both of one that runs, by day and night.
    stage.tick_ = 486.6;
    for (const std::uint32_t number : {0U, 1U}) {
        const TrainCar car{.car = number};
        stage.car_ = SelectionOf(car);
        const vec3 at = *stage.city_->TrainPosition(car, *stage.tick_);
        const vec3 middle = (at + *stage.city_->TrainPosition({.car = 1 - number}, *stage.tick_)) * 0.5F;
        for (const float meters : {24.0F, 160.0F}) {
            const vec3 from = middle + (glm::normalize(vec3{0.6F, 0.55F, 0.7F}) * (meters * kMeter));
            const Camera camera(kWidth, kHeight, 50.0F, 0.02F, 500.0F, from, glm::normalize(middle - from),
                                {0.0F, 1.0F, 0.0F});
            for (const bool night : {false, true}) {
                for (int frame = 0; frame < 8; ++frame) {
                    stage.Frame(Draw::Levels, camera, night ? kNight : kNoon, middle);
                }
                stage.Shot(std::format("train-car-{}-{}-{}", number + 1, static_cast<int>(meters),
                                       night ? "night" : "noon"));
            }
        }
    }
    stage.car_ = {};
    stage.tick_.reset();
}

}  // namespace mechapunk::trial
