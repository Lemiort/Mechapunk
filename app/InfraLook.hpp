#pragma once

// How the metro's infrastructure looks: the Forma models of its viaduct,
// rails, piers, platforms' canopies and benches, sign posts and buffer
// stops (assets/forma/metro_*.forma), and where each stands. Pure: the
// functions give the transforms, in world units with `unit` per meter,
// which CityView::AddInfra adds to the static batches.

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

#include <glm/ext/vector_float3.hpp>

#include "Finish.hpp"
#include "Transform.hpp"

namespace mechapunk {

enum class InfraPiece : std::uint8_t {
    Viaduct,
    Rail,
    PierCap,
    PierShaft,
    PierFoot,
    Canopy,
    CanopyLights,
    Bench,
    SignPost,
    BufferStop,
    BufferHeads,
    Count
};
inline constexpr std::size_t kInfraPieces = static_cast<std::size_t>(InfraPiece::Count);

// The model's file in models/metro/: "metro_viaduct" and so on.
[[nodiscard]] const char* InfraPieceName(InfraPiece piece);

struct InfraItem {
    InfraPiece piece{};
    Transform transform;
    glm::vec3 color{};
    bool glows{false};
    Finish finish{Finish::Matte};
    Pattern pattern{Pattern::None};
};

// One track's viaduct between two points of its rails' foot, `widthMeters`
// wide (the model is 3.6 m), stretched along to the span.
[[nodiscard]] InfraItem ViaductBetween(glm::vec3 from, glm::vec3 to, float widthMeters, float unit);
// What a viaduct's span is drawn as from afar (REQ-290): the unit cube, which
// stands on its base, as a beam with the span's ends, width and height.
[[nodiscard]] Transform BeamOf(const InfraItem& viaduct);
// A rail from one point of its foot to another.
[[nodiscard]] InfraItem RailBetween(glm::vec3 from, glm::vec3 to, float unit);
// A pier from the pavement (y 0) up under a deck `deckMeters` thick whose
// track's top is at `top`, its cap across the track heading `along`: the
// footing, the shaft and the cap.
[[nodiscard]] std::vector<InfraItem> PierUnder(glm::vec3 top, glm::vec3 along, float deckMeters, float unit);
// A buffer stop at `at` on the rails' foot, its buffers toward `toTrain`.
[[nodiscard]] std::array<InfraItem, 2> BufferStopAt(glm::vec3 at, glm::vec3 toTrain, float unit);
// A platform's canopy, its lamps and two benches: `edge` is the middle of
// its track edge on its floor, `out` the way across it from the track.
[[nodiscard]] std::vector<InfraItem> PlatformFurniture(glm::vec3 edge, glm::vec3 out, float unit);
// The pole of a station's M sign, standing at `foot`; the sign's box
// sits on it kSignPostMeters up.
inline constexpr float kSignPostMeters = 3.0F;
[[nodiscard]] InfraItem SignPostAt(glm::vec3 foot, float unit);

}  // namespace mechapunk
