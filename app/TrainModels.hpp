#pragma once

// REQ-155
// The cars of one picture, drawn from the models of TrainLook.hpp. The seats,
// and the leaves of doors that are all closed, are joined into one model a
// car (panes are not: glass seen through glass is drawn from the back); cars that no picture needs (ShadowReach.hpp) are left out.

#include <array>
#include <memory>
#include <span>
#include <vector>

#include <glm/ext/vector_float3.hpp>

#include "BootAssets.hpp"
#include "GameRenderer.hpp"
#include "Material.hpp"
#include "Mesh.hpp"
#include "RenderQueue.hpp"
#include "ShadowReach.hpp"
#include "TrainLook.hpp"

namespace mechapunk {

struct PosedCar {
    glm::vec3 position{0.0F};
    glm::vec3 forward{0.0F, 0.0F, 1.0F};
    bool turned{false};
    float slideLeft{0.0F};
    float slideRight{0.0F};
    CarLamps lamps{CarLamps::None};
    float rolledMeters{0.0F};
    bool selected{false};
};

class TrainModels {
public:
    void Clear() { cars_.clear(); }
    void Add(const PosedCar& car) { cars_.push_back(car); }
    // Queues the cars added; loads the models the first time. `unit` world
    // units to the meter.
    void Submit(RenderQueue& queue, const ShadowReach& reach, const RenderAssets& assets, const BootAssets* prepared,
                float unit);
    // The meshes of the selected car as last queued, glass and all, so that its
    // outline goes round the whole car and not round its windows.
    // REQ-342
    [[nodiscard]] std::span<const MeshRenderCommand> Outlined() const { return outlined_.GetDepthMeshes(); }

private:
    struct Piece {
        std::unique_ptr<Mesh> mesh;
        std::unique_ptr<Mesh> joined;  // All of a car's, for seats and closed doors.
        std::shared_ptr<const Material> material;
        bool glass{false};
    };

    void Load(const RenderAssets& assets, const BootAssets* prepared);

    std::vector<PosedCar> cars_;
    RenderQueue outlined_;
    std::array<Piece, kTrainPieces> pieces_{};
    bool loaded_{false};
};

}  // namespace mechapunk
