// REQ-308
// See IntercityWay.hpp.

#include "IntercityWay.hpp"

#include <algorithm>
#include <cstddef>
#include <functional>

#include <glm/geometric.hpp>

namespace mechapunk {

namespace {

using glm::vec3;

constexpr vec3 kConcrete{0.2F, 0.21F, 0.22F};
constexpr vec3 kRim{0.125F, 0.165F, 0.215F};
constexpr vec3 kBlack{0.004F, 0.004F, 0.005F};
constexpr vec3 kRedLight{1.0F, 0.14F, 0.09F};
constexpr vec3 kRedGlow{1.7F, 0.18F, 0.1F};

// The opening: both tracks with room at their sides, from under the viaduct to
// over the roof of a train.
constexpr float kOpeningHalf = 7.1F;
constexpr float kOpeningFrom = 12.5F;
constexpr float kOpeningTo = 20.5F;
constexpr float kPortalHeight = 26.0F;
constexpr float kBackMeters = 1.0F;

// A car rides on two bogies about this far from its middle.
constexpr float kBogieMeters = 6.0F;

}  // namespace

float TunnelMouth(float groundEdge, float trackEnd, std::span<const float> streets) {
    float mouth = std::min(groundEdge, trackEnd - kIntercityTrainMeters) - kPortalMeters;
    std::vector<float> fromTheEdge(streets.begin(), streets.end());
    std::ranges::sort(fromTheEdge, std::greater{});
    for (const float street : fromTheEdge) {
        if (mouth < street + kStreetClearMeters && mouth + kPortalMeters > street - kStreetClearMeters) {
            mouth = street - kStreetClearMeters - kPortalMeters;
        }
    }
    return mouth;
}

std::vector<float> StreetsAcross(const sim::City& city) {
    std::vector<float> streets;
    if (!city.centre) {
        return streets;
    }
    const sim::LandRect& strip = city.centre->strip;
    for (const sim::CityEdge& edge : city.edges) {
        const sim::CityNode& from = city.nodes[edge.from.value];
        const sim::CityNode& to = city.nodes[edge.to.value];
        if (from.z == to.z && std::min(from.x, to.x) < strip.x1 && std::max(from.x, to.x) > strip.x0) {
            streets.push_back(static_cast<float>(from.z));
        }
    }
    return streets;
}

std::vector<ObjectDraw> PortalDraws() {
    std::vector<ObjectDraw> draws;
    const auto box = [&](vec3 from, vec3 to, vec3 color, vec3 glow = vec3(0.0F)) {
        draws.push_back({.mesh = "",
                         .transform = {.position = {(from.x + to.x) * 0.5F, from.y, (from.z + to.z) * 0.5F},
                                       .rotationDegrees = vec3(0.0F),
                                       .scale = to - from},
                         .color = color,
                         .glow = glow,
                         .finish = Finish::Matte,
                         .pattern = glow == vec3(0.0F) && color == kConcrete ? Pattern::Concrete : Pattern::None});
    };
    // Its sides, what lies under the track and over the trains, and the dark.
    box({-kPortalHalfMeters, 0.0F, 0.0F}, {-kOpeningHalf, kPortalHeight, kPortalMeters}, kConcrete);
    box({kOpeningHalf, 0.0F, 0.0F}, {kPortalHalfMeters, kPortalHeight, kPortalMeters}, kConcrete);
    box({-kOpeningHalf, 0.0F, 0.0F}, {kOpeningHalf, kOpeningFrom, kPortalMeters}, kConcrete);
    box({-kOpeningHalf, kOpeningTo, 0.0F}, {kOpeningHalf, kPortalHeight, kPortalMeters}, kConcrete);
    box({-kOpeningHalf, kOpeningFrom, kPortalMeters - kBackMeters}, {kOpeningHalf, kOpeningTo, kPortalMeters}, kBlack);
    // Black walls inside, so that no light shows how short it is.
    for (const float side : {-1.0F, 1.0F}) {
        const float inner = side * (kOpeningHalf - 0.1F);
        const float outer = side * kOpeningHalf;
        box({std::min(inner, outer), kOpeningFrom, 1.0F}, {std::max(inner, outer), kOpeningTo, kPortalMeters - kBackMeters}, kBlack);
    }
    box({-kOpeningHalf, kOpeningTo - 0.1F, 1.0F}, {kOpeningHalf, kOpeningTo, kPortalMeters - kBackMeters}, kBlack);
    // A rim round the mouth, with the red line of the station.
    box({-kPortalHalfMeters, kPortalHeight, -0.6F}, {kPortalHalfMeters, kPortalHeight + 1.4F, kPortalMeters}, kRim);
    box({-kOpeningHalf, kOpeningTo + 0.6F, -0.25F}, {kOpeningHalf, kOpeningTo + 0.9F, 0.0F}, kRedLight, kRedGlow);
    return draws;
}

IntercityPoses PosesOf(const sim::IntercityLine& line, const sim::IntercityTrain& train, float mouth) {
    const std::vector<sim::TrackMove> way =
        sim::IntercityWay(train.platform, train.phase == sim::IntercityTrain::Phase::Leaving);
    const auto at = [&](float offset) {
        const sim::TrackPose pose = sim::PoseOnCycle(line.track, way, 0, train.alongMm + (static_cast<double>(offset) * 1000.0),
                                                     0.0, false);
        return vec3{static_cast<float>(pose.x), static_cast<float>(pose.y), static_cast<float>(pose.z)};
    };
    IntercityPoses cars;
    for (std::size_t index = 0; index < cars.size(); ++index) {
        const float along = kIntercityCars.at(index).along;
        const vec3 front = at(along + kBogieMeters);
        const vec3 back = at(along - kBogieMeters);
        IntercityPose& car = cars.at(index);
        car = {.position = (front + back) * 0.5F, .forward = glm::normalize(front - back)};
        // Its near end is past the mouth.
        const float half = (kIntercityCars.at(index).cab ? kIntercityNoseMeters : kIntercityMiddleMeters) * 0.5F;
        car.hidden = car.position.z - half > mouth;
    }
    return cars;
}

std::uint32_t IntercityCarNumber(const sim::IntercityTrain& train, std::uint32_t index) {
    const auto last = static_cast<std::uint32_t>(kIntercityCars.size()) - 1U;
    return train.phase == sim::IntercityTrain::Phase::Leaving ? last - index : index;
}

TrainChoice ChoiceOf(const sim::IntercityTrain& train) {
    // It faces the buffers as it stands: the platform between the tracks is on
    // the left of the eastern one and on the right of the western.
    return {.doors = static_cast<float>(train.doors),
            .side = train.platform == 0 ? 1 : 0,
            .lamps = CarLamps::Head,
            .rolled = static_cast<float>(train.alongMm * 0.001)};
}

}  // namespace mechapunk
