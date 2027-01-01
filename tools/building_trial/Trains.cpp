// REQ-342
// The part of the building trial that clicks on metro cars through a day, sees
// that a car never leaps to the other end of its train, and takes pictures of
// one that is selected. The intercity's cars too, and how well the speed that is
// shown agrees with what is drawn (REQ-344, REQ-346).

#include <algorithm>
#include <array>
#include <cstdint>
#include <cmath>
#include <format>
#include <optional>
#include <print>
#include <tuple>
#include <vector>

#include <glm/geometric.hpp>

#include "IntercityWay.hpp"
#include "Stage.hpp"
#include "mechapunk/sim/Intercity.hpp"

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

// Clicks on every intercity car while a train is in the city, with the station
// open while the car is in its hall, and the farthest step of any.
void ClickIntercity(Stage& stage, const Camera& above) {
    int clicks = 0;
    int met = 0;
    float farthest = 0.0F;
    for (std::uint32_t number = 0; number < kIntercityCars.size(); ++number) {
        for (std::uint32_t train = 0; train < 6; ++train) {
            const TrainCar car{.line = kIntercityLine, .train = train, .car = number};
            std::optional<vec3> last;
            for (int step = 0; step < 144000; ++step) {
                const double tick = step * 0.01;
                const auto at = stage.city_->TrainPosition(car, tick);
                if (at && last) {
                    farthest = std::max(farthest, glm::distance(*at, *last) / kMeter);
                }
                last = at;
                if (!at || step % 37 != 0) {
                    continue;
                }
                stage.tick_ = tick;
                stage.car_ = SelectionOf(car);
                stage.car_.building = stage.city_->PlaceOf(car, tick).building;
                stage.Frame(Draw::Levels, above, kNoon, {});
                const vec3 middle = *at + vec3{0.0F, 2.0F * kMeter, 0.0F};
                const vec3 way = glm::normalize(vec3{0.02F, -1.0F, 0.01F});
                const auto pick = stage.city_->PickAt({.origin = middle - (way * 20.0F), .direction = way});
                ++clicks;
                if (pick && pick->car == car && !stage.city_->OutlinedCar().empty()) {
                    ++met;
                } else if (clicks - met < 8) {
                    std::println("  missed intercity train {} car {} at {:.2f}, z {:.0f} m, {}", train, number, tick,
                                 at->z / kMeter,
                                 !pick ? "nothing" : pick->robot.IsValid() ? "a robot" : pick->car ? "another car" : "a building");
                }
            }
        }
    }
    stage.car_ = {};
    std::println("intercity: {} clicks, {} met their car; a step of 0.01 min moves one at most {:.1f} m", clicks, met,
                 farthest);
}

// The speed shown for what is selected, in m/min, against where it is drawn a
// moment before and after.
void CompareSpeeds(Stage& stage) {
    RenderQueue queue;
    const auto drawn = [&](const Selection& selection, double tick) {
        queue.Clear();
        stage.cast_->Begin(1.0F / 60.0F, true, stage.frame_->directory);
        stage.city_->Submit(queue, *stage.frame_, tick, selection, 1.0F, {});
        const auto car = SelectedCar(selection);
        return car ? stage.city_->TrainPosition(*car, tick) : stage.city_->DrawnRobotPosition(selection.robot);
    };
    const auto compare = [&](const char* name, const std::vector<Selection>& selections) {
        int samples = 0;
        int right = 0;
        double fastest = 0.0;
        double slowest = 1e9;
        double worst = 0.0;
        for (const Selection& selection : selections) {
            for (const double part : {0.13, 0.52, 0.83}) {
                const double tick = static_cast<double>(stage.frame_->tick) + part;
                const auto before = drawn(selection, tick - 0.004);
                const auto after = drawn(selection, tick + 0.004);
                const auto now = drawn(selection, tick);
                if (!before || !after || !now) {
                    continue;
                }
                const double shown = stage.city_->SelectedSpeed();
                const double off = std::abs(shown - (glm::distance(*before, *after) / (kMeter * 0.008)));
                ++samples;
                right += off < 1.0 / 0.06 ? 1 : 0;
                worst = std::max(worst, off);
                fastest = std::max(fastest, shown);
                if (shown > 0.0) {
                    slowest = std::min(slowest, shown);
                }
            }
        }
        std::println("speeds: {}: {} samples, {} within 1 km/h, worst off {:.0f} km/h; shown {:.1f} to {:.1f} km/h", name,
                     samples, right, worst * 0.06, samples > 0 ? slowest * 0.06 : 0.0, fastest * 0.06);
    };
    std::vector<Selection> walkers;
    std::vector<Selection> workers;
    for (const RobotFrame& robot : stage.frame_->robots) {
        auto& list = robot.activity == sim::RobotActivity::Walking ? walkers : workers;
        if (list.size() < 150) {
            list.push_back({.robot = robot.id});
        }
    }
    std::vector<Selection> cars;
    const auto& lines = stage.city_->Transit().Lines();
    for (std::uint32_t line = 0; line < lines.size(); ++line) {
        for (std::uint32_t train = 0; train < lines[line].trains; ++train) {
            cars.push_back(SelectionOf(TrainCar{.line = line, .train = train}));
        }
    }
    compare("robots on their way", walkers);
    compare("other robots", workers);
    compare("metro cars", cars);
}

// One intercity car selected: on the viaduct, and in the open station.
void PictureIntercity(Stage& stage) {
    for (const auto& [name, tick, meters] : {std::tuple{"line", 419.4, 70.0F}, {"hall", 430.0, 45.0F}}) {
        const TrainCar car{.line = kIntercityLine, .car = 1};
        const auto at = stage.city_->TrainPosition(car, tick);
        if (!at) {
            std::println("intercity: no car at {}", tick);
            continue;
        }
        stage.tick_ = tick;
        stage.car_ = SelectionOf(car);
        stage.car_.building = stage.city_->PlaceOf(car, tick).building;
        const vec3 from = *at + (glm::normalize(vec3{0.7F, 0.7F, 0.4F}) * (meters * kMeter));
        const Camera camera(kWidth, kHeight, 50.0F, 0.02F, 500.0F, from, glm::normalize(*at - from), {0.0F, 1.0F, 0.0F});
        for (const bool night : {false, true}) {
            for (int frame = 0; frame < 8; ++frame) {
                stage.Frame(Draw::Levels, camera, night ? kNight : kNoon, *at);
            }
            stage.Shot(std::format("intercity-car-{}-{}", name, night ? "night" : "noon"));
        }
    }
    stage.car_ = {};
    stage.tick_.reset();
}

}  // namespace

void ShowTrains(Stage& stage) {
    WatchForLeaps(stage);
    CompareSpeeds(stage);
    const auto& lines = stage.city_->Transit().Lines();
    const Camera above(kWidth, kHeight, 50.0F, 0.02F, 500.0F, {0.0F, 40.0F, 0.0F}, {0.0F, -1.0F, 0.01F},
                       {0.0F, 1.0F, 0.0F});
    ClickIntercity(stage, above);
    PictureIntercity(stage);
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
