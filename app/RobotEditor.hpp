#pragma once

// REQ-293
// The viewer's robot: put together part by part and garment by garment, drawn
// alone as the game draws it, standing, walking, sitting or lying. Nothing of
// it is saved. Only the part files of the look shown are read, when it is
// first shown.

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "AsyncAssetLoader.hpp"
#include "BakedClips.hpp"
#include "Camera.hpp"
#include "GameRenderer.hpp"
#include "InstanceGroup.hpp"
#include "Mesh.hpp"
#include "RenderQueue.hpp"
#include "RobotMotion.hpp"
#include "RobotPictures.hpp"
#include "RobotStore.hpp"

namespace mechapunk {

// What the user has chosen (data-model.md "State").
struct RobotState {
    RobotChoice choice;
    RobotAct act{RobotAct::Standing};
    bool playing{true};
    float moment{};  // Of the clip, 0 to 1, when held.
    int seed{1};     // Of the city a robot is taken from, and its number.
    int number{1};
};

class RobotEditor {
public:
    // Reads nothing until `Ready` is first asked.
    RobotEditor(RenderAssets& assets, float unitsPerMeter, std::filesystem::path directory);

    // Reads the catalogue and the clips once; false, with `Problem`, when
    // they cannot be read.
    [[nodiscard]] bool Ready();
    [[nodiscard]] const std::string& Problem() const noexcept { return problem_; }

    // The look of outfit `index` of `sim::Outfits()`, with the head of the
    // character the catalogue took it from.
    [[nodiscard]] RobotChoice OutfitChoice(std::size_t index);

    // Asks for the parts of the look, to be drawn from then on, at one level
    // of detail when `held` is not `kLevelAsInGame` (research.md R5).
    void Show(const RobotState& state, int held);
    // The level of the last picture: the held one, or the game's own.
    [[nodiscard]] int DrawnLevel() const noexcept { return drawnLevel_; }
    // The parts of the look that have nothing to draw at `level`.
    [[nodiscard]] std::string NothingAt(int level) const;
    // The choices, inside the window open; true when one changed.
    [[nodiscard]] bool Panel(RobotState& state);
    void Submit(RenderQueue& queue, const Camera& camera, float seconds);
    // The design whose "as item" button was pressed in the panel, else empty;
    // asked once.
    [[nodiscard]] std::string_view TakeOpened() noexcept { return std::exchange(opened_, {}); }
    // The catalogue read; call after `Ready`.
    [[nodiscard]] const RobotCatalogue& Catalogue() const noexcept { return catalogue_; }
    [[nodiscard]] const std::filesystem::path& Directory() const noexcept { return directory_; }

    // Whether parts are still being read.
    [[nodiscard]] bool Loading();
    // Whether every piece of the look shown can be drawn.
    [[nodiscard]] bool Complete();

private:
    struct Part {
        std::optional<RobotPartFile> file;
        std::array<std::optional<DecodedImage>, kRobotPictures.size()> pictures;
        std::size_t pending{};
        bool built{false};
        std::shared_ptr<Material> material;
        std::vector<ModelData> fits;
    };
    // The mesh of one fit and its single instance.
    struct Drawn {
        std::unique_ptr<Mesh> mesh;
        std::unique_ptr<InstanceGroup> group;
    };

    void Request(std::size_t number);
    void Poll();
    [[nodiscard]] Drawn* DrawnOf(const RobotPiece& piece);
    [[nodiscard]] ModelData Held(const ModelData& fit) const;

    RenderAssets& assets_;
    float unitsPerMeter_;
    std::filesystem::path directory_;
    bool read_{false};
    std::string problem_;
    RobotCatalogue catalogue_;
    std::optional<RobotLookBook> looks_;
    std::optional<AnimationSet> animations_;
    std::unique_ptr<Mesh> standIn_;
    std::unique_ptr<BakedClips> clips_;
    std::map<std::size_t, Part> parts_;
    // The groups borrow the meshes and the clips, so they go first.
    std::map<std::pair<std::uint16_t, std::uint16_t>, Drawn> drawn_;
    std::vector<RobotPiece> pieces_;
    RobotState state_;
    std::string_view opened_;
    int held_{-1};
    int drawnLevel_{};
    // Last, so its workers end before what their results go to.
    AsyncAssetLoader loader_;
};

}  // namespace mechapunk
