#pragma once

// REQ-285
// The building trial's view of a building: its pieces, its walls and window
// cells, and its pieces as the game draws them, chosen by kind.

#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <vector>

#include "BuildingKit.hpp"
#include "CityView.hpp"
#include "FacadeKinds.hpp"
#include "GameRenderer.hpp"
#include "MeshBatch.hpp"

namespace mechapunk {

namespace trial {

struct Item {
    const Mesh* mesh{};
    Transform transform;
    std::shared_ptr<const Material> material;
};

struct TrialBuilding {
    std::uint64_t id{};
    KitParams params;
    std::function<WindowRoom(std::uint32_t)> room;
    CityView::BuildingShape shape;
    std::vector<KitPiece> pieces;
    Facades facades;
    // In the world.
    glm::vec3 low{0.0F};
    glm::vec3 high{0.0F};
};

using Batches = std::vector<MeshBatch>;

}  // namespace trial

// What the trial reads out of the game's own classes.
struct BuildingTrial {
    // Takes the batches of finished buildings out of the view, which then draws
    // everything else; `buildings` are filled in the city's order.
    static std::map<std::uint64_t, trial::Batches> TakeBuildings(CityView& view, const sim::City& city,
                                                                 std::vector<trial::TrialBuilding>& buildings);
    // The pieces `keep` takes, as the game draws them, or `plain`, with air conditioners as boxes.
    static std::vector<trial::Item> ItemsOf(CityView& view, const trial::TrialBuilding& building,
                                            const std::function<bool(const KitPiece&)>& keep, bool plain = false);
    // Takes the metro's spans out of the view: what a simpler viaduct can save.
    static std::size_t DropSpans(CityView& view);
    static GBuffer& Buffer(GameRenderer& renderer) { return *renderer.gBuffer_; }
    static std::shared_ptr<Shader> Surface(GameRenderer& renderer) { return renderer.meshShader_; }
};

namespace trial {

inline constexpr float kScale = CityView::kUnitsPerMeter;

[[nodiscard]] TrialBuilding MakeBuilding(std::uint64_t id, const KitParams& params,
                                         std::function<WindowRoom(std::uint32_t)> room,
                                         const CityView::BuildingShape& shape);
[[nodiscard]] Batches BatchItems(const std::vector<Item>& items);
[[nodiscard]] glm::vec3 ToWorld(const TrialBuilding& building, glm::vec3 meters);
// A direction of the lot, in the world.
[[nodiscard]] glm::vec3 Turned(const TrialBuilding& building, glm::vec3 direction);
[[nodiscard]] glm::vec3 CenterOf(const KitPiece& piece);

}  // namespace trial
}  // namespace mechapunk
