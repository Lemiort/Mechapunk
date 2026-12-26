#pragma once

// REQ-285
// Simple buildings of the trial: walls with tiles and a few boxes, merged by
// the square of the city they stand in (specs/005-building-lod/data-model.md
// "SimpleForm" and "District"), and the window map that lights their panes.

#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <utility>
#include <vector>

#include "Buildings.hpp"
#include "Mesh.hpp"
#include "RenderQueue.hpp"
#include "Tiles.hpp"

namespace mechapunk::trial {

// The light of a pane as the window map holds it, by the rules of WindowLit
// and InteriorWindow.fsh.
[[nodiscard]] std::uint8_t LightByte(const TrialBuilding& building, const KitPiece& pane);
// The dice of a pane's room, as InteriorWindow.fsh rolls them: .x the pane's
// own, .y the storey and the wall that a hall's bays and light go by.
[[nodiscard]] glm::uvec2 DiceOf(const TrialBuilding& building, const KitPiece& pane);

struct FormMeshes {
    std::vector<ModelVertex> walls;  // Four a wall.
    std::vector<Item> boxes;
};

class SimpleCity {
public:
    SimpleCity(GameRenderer& renderer, CityView& view, const Tiles& tiles,
               const std::vector<const TrialBuilding*>& buildings);
    ~SimpleCity();
    SimpleCity(const SimpleCity&) = delete;
    SimpleCity& operator=(const SimpleCity&) = delete;

    // Starts again with squares this many metres wide and nothing simple.
    void SetDistricts(float meters);
    // Whether a building is simple now; its district is stale until `Update`.
    void Set(std::uint64_t building, bool simple);
    struct Work {
        std::size_t districts{};
        double milliseconds{};
        double longest{};
    };
    // Puts stale districts together, no more once `budget` milliseconds are gone.
    Work Update(double budget = 1.0e9);
    void Submit(RenderQueue& queue) const;
    void SetGlow(float glow) { facade_->SetEmissiveColor(glm::vec3(glow)); }
    // Writes the panes' light alone (SimpleFacade.fsh's compare).
    void Compare(bool on) { facade_->SetVector("compare", glm::vec4(on ? 1.0F : 0.0F)); }

    [[nodiscard]] std::size_t Draws() const;
    [[nodiscard]] std::size_t Triangles() const;
    [[nodiscard]] std::size_t DistrictCount() const { return districts_.size(); }
    [[nodiscard]] std::size_t Cells() const { return cells_; }
    [[nodiscard]] double FormSeconds() const { return formSeconds_; }

private:
    struct District {
        std::set<std::uint64_t> simple;
        std::unique_ptr<Mesh> walls;
        Batches boxes;
        std::size_t triangles{};
        bool stale{false};
    };
    using Square = std::pair<int, int>;
    void Build(District& district);

    std::shared_ptr<Material> surface_;
    std::shared_ptr<Material> facade_;
    std::map<std::uint64_t, FormMeshes> forms_;
    std::map<std::uint64_t, glm::vec3> places_;
    std::map<Square, District> districts_;
    float size_{};
    std::size_t cells_{};
    double formSeconds_{};
    GLuint windows_{};
    GLuint dice_{};
};

}  // namespace mechapunk::trial
