#pragma once

// The two ways the trial draws its city of robots (task T012, REQ-277): the
// box figures of today, or parts in crowds (app/RobotCrowds.hpp).

#include <cstddef>
#include <filesystem>
#include <memory>

#include <glm/ext/vector_float3.hpp>

#include "Camera.hpp"
#include "GameRenderer.hpp"
#include "RenderQueue.hpp"

namespace mechapunk::trial {

// World units per metre, the game's scale.
inline constexpr float kScale = 0.05F;
// Metres between neighbours in the square the robots stand in.
inline constexpr float kSpacing = 2.0F;

// Where robot `index` of `count` stands, in world units; the square is
// centred on the origin.
[[nodiscard]] glm::vec3 PlaceOf(std::size_t index, std::size_t count);

class Figures {
public:
    Figures() = default;
    Figures(const Figures&) = delete;
    Figures& operator=(const Figures&) = delete;
    Figures(Figures&&) = delete;
    Figures& operator=(Figures&&) = delete;
    virtual ~Figures() = default;

    // Queues every robot as they are `seconds` into the trial, seen from
    // `camera`.
    virtual void Submit(RenderQueue& queue, const Camera& camera,
                        float seconds) = 0;
    // Whether nothing is being loaded for the view any more.
    [[nodiscard]] virtual bool Settled() const { return true; }
    // The parts with full-size pictures; 0 for the box figures.
    [[nodiscard]] virtual std::size_t FullParts() const { return 0; }
    // The crowds the robots are drawn in; 0 for the box figures.
    [[nodiscard]] virtual std::size_t CrowdCount() const { return 0; }
};

[[nodiscard]] std::unique_ptr<Figures> MakeBoxFigures(RenderAssets& assets,
                                                      std::size_t robots);

// Reads clips.glb, catalogue.json, the part files and the pictures from
// `directory`. Throws std::runtime_error with the reason.
[[nodiscard]] std::unique_ptr<Figures> MakePartFigures(
    RenderAssets& assets, std::size_t robots,
    const std::filesystem::path& directory);

}  // namespace mechapunk::trial
