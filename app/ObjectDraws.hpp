#pragma once

// REQ-259
// What an object draws, as plain data in meters, so that the game and the
// viewer draw it the same way and tests can read it without a graphics card
// (specs/006-object-viewer/data-model.md "Draw").

#include <array>
#include <cstdint>
#include <functional>
#include <span>
#include <string>
#include <vector>

#include <glm/ext/vector_float3.hpp>

#include "BuildingKit.hpp"
#include "Finish.hpp"
#include "KitLook.hpp"
#include "Props.hpp"
#include "Transform.hpp"
#include "mechapunk/sim/Land.hpp"
#include "mechapunk/sim/Random.hpp"

namespace mechapunk {

// How see-through glass is.
inline constexpr float kGlassOpacity = 0.3F;

struct ObjectDraw {
    std::string mesh;     // A model's path without ".obj"; empty: the unit box.
    Transform transform;  // The box's base sits on y.
    glm::vec3 color{1.0F};
    glm::vec3 glow{0.0F};
    Finish finish{Finish::Matte};
    Pattern pattern{Pattern::None};
    bool glass{false};
    float opacity{1.0F};
    int poster{-1};
};

struct DrawBounds {
    glm::vec3 minimum{0.0F};
    glm::vec3 maximum{0.0F};
};
// The box round `draws`; `meshBounds` gives a model's own box.
[[nodiscard]] DrawBounds BoundsOf(std::span<const ObjectDraw> draws,
                                  const std::function<DrawBounds(const std::string&)>& meshBounds);

// How one part of a box prop looks; `tint` colors the tinted ones.
struct PartLook {
    glm::vec3 color{1.0F};
    glm::vec3 glow{0.0F};
    bool glows{false};
    Finish finish{Finish::Matte};
    Pattern pattern{Pattern::None};
};
[[nodiscard]] PartLook LookOfPart(const PropPart& part, glm::vec3 tint);

// A piece of furniture or a part of a building at its modelled size, hanging
// at its lift, as the kit draws it; `upholstery` picks the piece's colors.
[[nodiscard]] std::vector<ObjectDraw> OrnamentDraws(Ornament ornament, const KitMeshes& meshes,
                                                    std::uint32_t upholstery = 0);
// A box prop at the origin, each part in its own color.
[[nodiscard]] std::vector<ObjectDraw> PropDraws(PropKind kind);
[[nodiscard]] std::vector<ObjectDraw> PropDrawsAt(PropKind kind, glm::vec3 origin, float yawDegrees);
// A sign of the poster's shape, wearing it.
[[nodiscard]] std::vector<ObjectDraw> SignDraws(int poster);

// One box of a building going up, between two corners on the lot.
struct SiteBox {
    glm::vec3 minimum{0.0F};
    glm::vec3 maximum{0.0F};
    glm::vec3 color{1.0F};
};
// The plates, columns, scaffold and crane of a site with `floors` standing.
[[nodiscard]] std::vector<SiteBox> SiteBoxes(std::uint32_t floors, float floorMeters, std::uint32_t lotWidth,
                                             std::uint32_t lotDepth);
[[nodiscard]] std::vector<ObjectDraw> SiteDraws(std::uint32_t floors, std::uint32_t lotWidth, std::uint32_t lotDepth);

// A park about its middle: the grass and the path, both standing on the
// ground, and the trees and benches.
struct ParkSlab {
    glm::vec3 size{1.0F};
    glm::vec3 color{1.0F};
    Pattern pattern{Pattern::None};
};
struct ParkProp {
    PropKind kind{PropKind::Tree};
    glm::vec3 offset{0.0F};
    float yawDegrees{};
};
struct ParkShape {
    std::array<ParkSlab, 2> slabs;
    std::vector<ParkProp> props;
};
[[nodiscard]] ParkShape ShapeOfPark(sim::LandRect lot, sim::Pcg32& random);
[[nodiscard]] std::vector<ObjectDraw> ParkDraws(sim::LandRect lot, sim::Pcg32& random);

}  // namespace mechapunk
