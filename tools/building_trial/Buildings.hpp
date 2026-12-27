#pragma once

// REQ-285
// The building trial's view of a building: its pieces, its walls and window
// cells, and its pieces as the game draws them, chosen by kind.

#include <cstdint>
#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <span>
#include <vector>

#include "BuildingBatches.hpp"
#include "BuildingKit.hpp"
#include "CityView.hpp"
#include "FacadeKinds.hpp"
#include "GameRenderer.hpp"
#include "KitLook.hpp"
#include "MeshBatch.hpp"

namespace mechapunk {

namespace trial {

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
using Item = StaticCopy;

}  // namespace trial

// What the trial reads out of the game's own classes.
struct BuildingTrial {
    // Takes the batches of finished buildings out of the view, which then draws
    // everything else; `buildings` are filled in the city's order.
    static BuildingBatches TakeBuildings(CityView& view, const sim::City& city,
                                         std::vector<trial::TrialBuilding>& buildings);
    // The pieces `keep` takes, as the game draws them.
    static std::vector<trial::Item> ItemsOf(CityView& view, const trial::TrialBuilding& building,
                                            const std::function<bool(const KitPiece&)>& keep);
    static std::vector<trial::Item> ItemsOf(CityView& view, const trial::TrialBuilding& building, std::span<const KitDraw> draws);
    static const KitMeshes& Meshes(CityView& view);
    // Writes what the view draws for sites, parks, platforms and depots
    // (Draws.cpp). The view cannot draw pictures afterwards.
    static void WriteDraws(CityView& view, const std::filesystem::path& file);
    // Gives the building its simple form, as CityView::AddKit does.
    static void SetSimple(CityView& view, const trial::TrialBuilding& building, BuildingBatches& batches);
    // Whether viaducts far away are drawn as beams.
    static void SetBeams(CityView& view, bool beams) { view.tracks_.beams = beams; }
    static GBuffer& Buffer(GameRenderer& renderer) { return *renderer.gBuffer_; }
    static std::shared_ptr<Shader> Surface(GameRenderer& renderer) { return renderer.meshShader_; }
};

namespace trial {

inline constexpr float kScale = CityView::kUnitsPerMeter;

[[nodiscard]] TrialBuilding MakeBuilding(std::uint64_t id, const KitParams& params,
                                         std::function<WindowRoom(std::uint32_t)> room,
                                         const CityView::BuildingShape& shape);
[[nodiscard]] glm::vec3 ToWorld(const TrialBuilding& building, glm::vec3 meters);
// A direction of the lot, in the world.
[[nodiscard]] glm::vec3 Turned(const TrialBuilding& building, glm::vec3 direction);
[[nodiscard]] glm::vec3 CenterOf(const KitPiece& piece);

}  // namespace trial
}  // namespace mechapunk
