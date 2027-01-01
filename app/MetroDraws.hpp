#pragma once

// REQ-261
// What the metro's depots and stations are made of, as plain data in world
// units, so that the city view and the viewer lay the same pieces and tests
// can read them without a graphics card.

#include <cstdint>
#include <vector>

#include <glm/ext/vector_float3.hpp>

#include "Finish.hpp"
#include "InfraLook.hpp"
#include "TrainLook.hpp"
#include "ObjectDraws.hpp"

namespace mechapunk {

// A straight line's frame: its first station's deck, the way along it and
// across it, and the meters back to the city's edge.
struct LineFrame {
    glm::vec3 origin;
    glm::vec3 along;
    glm::vec3 across;
    float edge{};
};

// A depot on its building's roof, in meters in its line's frame.
struct DepotPlace {
    std::uint64_t building{};
    float alongSign{1.0F};
    float acrossSign{1.0F};
    float lead{};                // The track from the curve to the throat.
    std::vector<float> sidings;  // One per train.
};

// A platform of the guideway: its middle on its floor, the way along it, and
// the way out from the track to it.
struct PlatformFrame {
    glm::vec3 middle;
    glm::vec3 along;
    glm::vec3 out;
};

// The stairs at one end of a platform: the top beside its edge and the bottom
// on the pavement past its end.
struct Stairs {
    glm::vec3 top;
    glm::vec3 bottom;
    int steps{1};
};

// On a roof, in meters across the line from its middle: the lead track on to
// the throat, the throat fanning out, and the sidings under the shed.
inline constexpr float kThroatFrom = 11.0F;
inline constexpr float kSidingsFrom = 19.0F;
inline constexpr float kSidingsTo = 46.5F;
// The sidings keep this far inside the building's ends along the line.
inline constexpr float kSidingInset = 2.5F;
// The straight pieces the curve into a roof depot is drawn in.
inline constexpr int kCurveSteps = 8;
// The edge depot's shed and throat, in meters along the line.
inline constexpr float kEdgeLength = 32.0F;
inline constexpr float kEdgeThroat = 12.0F;

struct MetroBox {
    glm::vec3 minimum{0.0F};
    glm::vec3 maximum{0.0F};
    glm::vec3 color{1.0F};
    bool glows{false};
    Finish finish{Finish::Matte};
    float opacity{1.0F};  // Under 1: glass.
};

// A box turned to run from one point to another.
struct MetroBeam {
    glm::vec3 from{0.0F};
    glm::vec3 to{0.0F};
    float width{};
    float height{};
    glm::vec3 color{1.0F};
};

struct MetroPieces {
    std::vector<MetroBox> boxes;
    std::vector<MetroBeam> beams;
    std::vector<InfraItem> infra;
};

// A point `meters` along a line and `across` meters to its side.
[[nodiscard]] glm::vec3 LinePoint(const LineFrame& frame, float meters, float across);
// Where the edge depot's throat starts, in meters along the line.
[[nodiscard]] float EdgeDepotStart(float edge);
// Meters along the line where the curve into a roof depot leaves the up track.
[[nodiscard]] float DepotJunction(const DepotPlace& depot);
// A point of that curve, t from 0 (on the up track) to 1; a rail follows its
// own circle, `outward` meters wider.
[[nodiscard]] glm::vec3 DepotCurvePoint(const LineFrame& frame, const DepotPlace& depot, float t,
                                        float outward = 0.0F);

// The two rails of a track between two points at their foot.
void LayRails(MetroPieces& pieces, glm::vec3 from, glm::vec3 to);

// The depot beyond the city's edge, with a siding for each of `trains`.
[[nodiscard]] MetroPieces EdgeDepotPieces(const LineFrame& frame, std::uint32_t trains);
// The depot on a roof of a line `lengthMeters` long. `laid`: the simulation's
// guideway has the track already, so only the deck and the shed are left.
[[nodiscard]] MetroPieces RoofDepotPieces(const LineFrame& frame, const DepotPlace& depot, float lengthMeters,
                                          bool laid, bool lineEnds = true);

// The stairs at one end of a platform (`end` is -1 or +1 along it).
[[nodiscard]] Stairs StairsBeside(const PlatformFrame& frame, float end);
// A station's platform with its canopy frame, benches, piers, and the stairs
// and M sign at each end.
[[nodiscard]] MetroPieces StationPieces(const PlatformFrame& frame);
// The glass lying on the canopy and the curb round it.
[[nodiscard]] MetroPieces StationRoofPieces(const PlatformFrame& frame);

// The viewer's own samples of the metro, each about the origin, along x.
[[nodiscard]] MetroPieces PlatformSample();
// Two tracks on 20 m of viaduct, with its piers.
[[nodiscard]] MetroPieces ViaductSample();
// A buffer stop at the end of 4 m of track.
[[nodiscard]] MetroPieces BufferStopSample();
// The depot at the city's edge or on a roof, with `sidings` tracks.
[[nodiscard]] MetroPieces DepotSample(bool roof, std::uint32_t sidings);

// How the viewer's train stands (data-model.md "State").
struct TrainChoice {
    int cars{2};
    float doors{};  // From 0, closed, to 1.
    int side{};     // Whose doors open: 0 the right of the way it faces, 1 the left.
    CarLamps lamps{CarLamps::None};  // At the driving end; with two cars the other end shows the other.
    bool rolling{false};
    float rolled{};  // Meters.
};
// The train's cars, facing along x with their floor over the ground.
[[nodiscard]] std::vector<ObjectDraw> TrainObjectDraws(const TrainChoice& choice);
// Where its lamps light from, in meters; `beam` for the car whose head lamps
// are on.
struct TrainLamps {
    std::vector<glm::vec3> saloons;
    std::vector<CarLights> beams;
};
[[nodiscard]] TrainLamps TrainLampsOf(const TrainChoice& choice);

// The pieces as draws in meters.
[[nodiscard]] std::vector<ObjectDraw> MetroObjectDraws(const MetroPieces& pieces);

}  // namespace mechapunk
