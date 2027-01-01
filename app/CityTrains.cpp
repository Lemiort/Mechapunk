// The metro's trains as drawn (task T, step T3): each car from the models of
// task T1 (TrainLook.hpp), the doors on the platform's side sliding open at a
// stop, a seat at each drawn seated place and the lamps at the cabs.

#include "CityView.hpp"

#include <algorithm>

#include "CityViewInternal.hpp"
#include "TrainLook.hpp"
#include "TrainPick.hpp"

namespace mechapunk {
namespace {

// How far into a tunnel a car's middle is still drawn: longer than a car.
constexpr float kCarSeenMeters = 20.0F;

}  // namespace

// REQ-346
double CityView::SpeedOf(const TrainCar& car, double renderTick) const {
    const auto at = [&](double tick) { return IsIntercity(car) ? IntercityPosition(car, tick) : TrainPosition(car, tick); };
    const auto before = at(std::max(renderTick - kSpeedMinutes, 0.0));
    const auto after = at(renderTick + kSpeedMinutes);
    return before && after ? glm::distance(*before, *after) / (kS * 2.0 * kSpeedMinutes) : 0.0;
}

void CityView::SubmitTrains(RenderQueue& queue, const ShadowReach& reach) {
    trains_.Submit(queue, reach, assets_, prepared_, kS);
}

void CityView::PlaceTrains(double renderTick) {
    trains_.Clear();
    drawnCars_.clear();
    // The lights of this frame's cars, lit by UpdateLights (CityLights.cpp).
    trainBeams_.clear();
    trainSaloons_.clear();
    for (const sim::TrainState& state : metro_.TrainsAt(renderTick)) {
        const TrainPose train = TrainPoseOf(state);
        // How far it has rolled the way it faces: along the line while it
        // runs, along its way while it goes in or out of the depot. The
        // wheels turn with it (a jump when it turns round, standing).
        const double rolled = state.phase == sim::TrainState::Phase::Running && !state.onDepotWay
                                  ? (state.towardEnd ? state.meters : -state.meters)
                                  : state.alongMm * 0.001 * (state.depotBackward ? -1.0 : 1.0);
        const bool running = state.phase == sim::TrainState::Phase::Running;
        const LineFrame frame = FrameOf(state.line);
        // The doors on the platform's side slide open while it stands there.
        // REQ-156
        const vec3 right = RightOf(train.forward);
        const bool platformRight =
            glm::dot(frame.across * static_cast<float>(state.side), right) > 0.0F;
        const float slide = running ? static_cast<float>(state.doors) * kDoorSlideMeters : 0.0F;
        // Head lamps at the driving end and tail lamps at the other, out of
        // the depot; a train reversing in a tail track changes them over. The
        // car ahead (`cars` back) has its cab ahead, the other is turned.
        // REQ-158
        const bool lit = state.phase != sim::TrainState::Phase::InDepot;
        const CarLamps front = !lit                    ? CarLamps::None
                               : state.cabAhead >= 0.0 ? CarLamps::Head
                                                       : CarLamps::Tail;
        const std::uint32_t leading = AheadCar(city_, state);
        for (std::size_t index = 0; index < train.cars.size(); ++index) {
            const CarPose& car = train.cars.at(index);
            // Under the closed street, away from the mouths of the tunnels.
            // REQ-315
            if (!SeenBelow(underground_, car.position, belowOpen_, kCarSeenMeters)) {
                continue;
            }
            const bool ahead = index + 1 == train.cars.size();
            const CarLamps lamps = LampsOfCar(front, ahead);
            if (lit) {
                const CarLights lights = CarLightsOf(car.position, car.forward, !ahead, kS);
                trainSaloons_.push_back(lights.saloon);
                if (lamps == CarLamps::Head) {
                    trainBeams_.push_back(lights);
                }
            }
            const TrainCar number{.line = state.line, .train = state.train, .car = ahead ? leading : 1 - leading};
            drawnCars_.push_back({.car = number, .pose = car});
            trains_.Add({.position = car.position,
                         .forward = car.forward,
                         .turned = !ahead,
                         .slideLeft = platformRight ? 0.0F : slide,
                         .slideRight = platformRight ? slide : 0.0F,
                         .lamps = lamps,
                         .rolledMeters = static_cast<float>(rolled),
                         .selected = selectedCar_ == number});
        }
    }
}

}  // namespace mechapunk
