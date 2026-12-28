#pragma once

// REQ-260
// One object of the list, on the ground of the viewer with a grid of meters:
// its draws, its light and its size.

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include <glm/ext/vector_float3.hpp>

#include "GameRenderer.hpp"
#include "MeshBatch.hpp"
#include "LevelInfo.hpp"
#include "MetroDraws.hpp"
#include "ModelCache.hpp"
#include "ObjectDraws.hpp"
#include "ObjectList.hpp"
#include "RenderQueue.hpp"
#include "RobotEditor.hpp"
#include "Scene.hpp"

namespace mechapunk {

// The choices of the objects that have some (data-model.md "State").
struct ObjectState {
    int upholstery{};
    int poster{};
    int parkSize{1};
    int parkSeed{1};
    TrainChoice train;  // The metro's and the intercity train's.
    bool hallOpen{false};  // The station's hall without its vault.
    bool depotRoof{false};
    int depotSidings{2};
    RobotState robot;
    bool upsideDown{false};  // A part or garment, to see under it.
    int level{-1};           // The level of detail held; -1: as in the game.
};

class ObjectView {
public:
    ObjectView(RenderAssets& assets, Scene& scene, ModelCache& models, float unitsPerMeter);

    // Whether the viewer can draw it yet. Buildings are the lab's own.
    [[nodiscard]] static bool Offers(const Object& object);
    // Stands the object on the ground in the state chosen.
    void Show(const Object& object, const ObjectState& state);
    // Leaves nothing to draw and puts the lamp out.
    void Clear();
    // `daylight` from 0 (night) to 1: lamps come on as it fades.
    void Submit(RenderQueue& queue, float daylight, const Camera& camera, float seconds);
    [[nodiscard]] RobotEditor& Robot() noexcept { return robot_; }
    // The box round what is shown, in meters.
    [[nodiscard]] DrawBounds Bounds() const noexcept { return bounds_; }
    // The levels of what is shown, the one drawn last and what to say of it.
    [[nodiscard]] LevelInfo Levels() const;
    // Whether the last object drew anything.
    [[nodiscard]] bool Drew() const noexcept { return drew_; }

private:
    struct Pane {
        const Mesh* mesh{};
        Transform transform;
        std::shared_ptr<const Material> material;
        float opacity{1.0F};
    };
    [[nodiscard]] std::vector<ObjectDraw> DrawsOf(const Object& object, const ObjectState& state);
    [[nodiscard]] std::shared_ptr<const Material> MaterialOf(const ObjectDraw& draw) const;
    void AddGrid();
    void ShowItem(const Object& object, const ObjectState& state);
    void AddBatches(const std::vector<ObjectDraw>& draws, glm::vec3 shift, std::vector<MeshBatch>& into);
    // Which level the camera sees, and how far it is, for the switch.
    void Measure(const Camera& camera);
    void LightTrain(float night);

    RenderAssets& assets_;
    Scene& scene_;
    ModelCache& models_;
    float unitsPerMeter_;
    RobotEditor robot_;
    // The meshes of a part or garment shown as a thing of its own.
    struct LooseMesh {
        std::unique_ptr<Mesh> mesh;
        std::shared_ptr<Material> material;
        Transform transform;
        ModelData levels;  // Its level errors, to say which one is drawn.
    };
    std::vector<LooseMesh> loose_;
    // A viaduct seen from far away is plain beams.
    std::vector<MeshBatch> far_;
    ObjectKind kind_{};
    int held_{-1};
    std::vector<std::string> levelNames_;
    std::optional<int> gameLevel_;
    int drawn_{};
    float meters_{};
    std::string note_;
    bool robotShown_{false};
    std::size_t lamp_;  // The index of its spot light in the scene.
    // A train's lamps: the first of its two beams (spot lights) and of its two
    // saloon lamps (point lights), and where they stand, in meters.
    std::size_t beams_;
    std::size_t saloons_;
    TrainLamps trainLamps_;
    bool lampShown_{false};
    glm::vec3 bulb_{0.0F};
    std::vector<MeshBatch> batches_;
    std::vector<MeshBatch> grid_;
    std::vector<Pane> panes_;
    DrawBounds bounds_;
    bool drew_{false};
};

}  // namespace mechapunk
