#pragma once

// REQ-308
// Where the intercity trains are drawn: each car on the track by itself, so
// that they follow a crossover, and the tunnel mouth the track leaves the city
// by. Pure: in meters on the city's axes, so that tests read it without a
// graphics card.

#include <span>
#include <vector>

#include <glm/ext/vector_float3.hpp>

#include "IntercityTrain.hpp"
#include "ObjectDraws.hpp"
#include "mechapunk/sim/City.hpp"
#include "mechapunk/sim/Intercity.hpp"

namespace mechapunk {

// The tunnel's portal: a block this deep, whose open front looks at the city,
// at the edge of the ground.
inline constexpr float kPortalMeters = 26.0F;
// Where the front of the portal stands on z: its back at the ground's edge,
// but always so far from the end of the track that a whole train waits behind,
// and with the portal clear of `streets`, the ones that cross the track.
[[nodiscard]] float TunnelMouth(float groundEdge, float trackEnd, std::span<const float> streets);
// The middles on z of the streets that cross the intercity strip.
[[nodiscard]] std::vector<float> StreetsAcross(const sim::City& city);
// What stands on the ground keeps this far from the middle of a street.
inline constexpr float kStreetClearMeters = static_cast<float>(sim::kStreetHalfMeters) + 1.5F;
// Half the width of the portal: the strip of land kept free for the track.
inline constexpr float kPortalHalfMeters = 8.0F;
// The portal, about the middle of its front on the ground.
[[nodiscard]] std::vector<ObjectDraw> PortalDraws();

// The cars of a train; one that is wholly inside the portal is hidden, and so
// are those beyond.
[[nodiscard]] IntercityPoses PosesOf(const sim::IntercityLine& line, const sim::IntercityTrain& train, float mouth);
// The number of the car (TrainCar::car) posed at `index`, and the other way
// round: 0 nearest the buffers, which a train comes to forward and leaves
// backward.
// REQ-344
[[nodiscard]] std::uint32_t IntercityCarNumber(const sim::IntercityTrain& train, std::uint32_t index);
// How the train is drawn: its doors open to the platform between the tracks,
// and white lamps lead.
[[nodiscard]] TrainChoice ChoiceOf(const sim::IntercityTrain& train);

}  // namespace mechapunk
