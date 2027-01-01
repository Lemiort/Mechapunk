#pragma once

// The robot assets from disk to the crowds (task T033, REQ-281): the part
// files, the clips and the half-size pictures are read on NEE's loader
// workers, and the meshes and textures are made a few parts a frame, so the
// loading screen keeps moving (FR-026). A file that fails is logged and its
// part left out; without the catalogue or the clips there is no store, and
// the game runs without it (FR-029).

#include <array>
#include <cstddef>
#include <filesystem>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "AsyncAssetLoader.hpp"
#include "Material.hpp"
#include "ModelLoader.hpp"
#include "RobotAssets.hpp"
#include "RobotCrowds.hpp"
#include "RobotLook.hpp"
#include "RobotPictures.hpp"
#include "Texture.hpp"

namespace mechapunk {

class MaterialPalette;

// The material a part is drawn with: the palette's, with the part's pictures
// and glow. The loose parts and the viewer make theirs by it too.
[[nodiscard]] std::shared_ptr<Material> MakeRobotMaterial(MaterialPalette& palette, const RobotCataloguePart& part,
                                                          const RobotTextures& textures);

// The models of a part's fits; empty, with a warning, when they cannot be made.
[[nodiscard]] std::vector<ModelData> MakeRobotFits(const RobotCataloguePart& part, const RobotPartFile& file,
                                                   std::span<const std::string> joints, const Skeleton& skeleton);

class RobotStore {
public:
    // Reads the catalogue of `directory` and enqueues the rest; nullptr when
    // the catalogue cannot be read. The store must outlive the loader's work.
    [[nodiscard]] static std::shared_ptr<RobotStore> Enqueue(
        AsyncAssetLoader& loader, const std::filesystem::path& directory);

    // Makes up to `count` more parts; call once the loader is done, with the
    // OpenGL context current. True when nothing is left to make.
    bool Build(MaterialPalette& palette, std::size_t count);

    [[nodiscard]] std::size_t Built() const noexcept { return next_; }
    [[nodiscard]] std::size_t PartCount() const noexcept {
        return catalogue_.parts.size();
    }
    // Null until Build has returned true, or when the clips did not load.
    [[nodiscard]] RobotCrowds* Crowds() const noexcept {
        return looks_ ? crowds_.get() : nullptr;
    }
    [[nodiscard]] const RobotLookBook* Looks() const noexcept {
        return looks_ ? &*looks_ : nullptr;
    }
    // The parts' full-size pictures (REQ-283); null as long as `Crowds`.
    [[nodiscard]] RobotPictures* Pictures() const noexcept {
        return pictures_.get();
    }
    // The clip of that name, if clips.glb has it.
    [[nodiscard]] std::optional<std::size_t> ClipIndex(
        std::string_view name) const;
    [[nodiscard]] float WalkStride() const noexcept {
        return catalogue_.walkStride.value_or(0.0F);
    }
    // Each clip's length in seconds, in the order of clips.glb.
    [[nodiscard]] const std::vector<float>& ClipSeconds() const noexcept {
        return clipSeconds_;
    }

    // The right fist's way through each clip, in the same order.
    // REQ-347
    [[nodiscard]] const std::vector<std::vector<glm::vec3>>& FistWays() const noexcept { return fistWays_; }

private:
    struct Loaded {
        std::optional<RobotPartFile> file;
        // As in kRobotPictures.
        std::array<std::optional<DecodedImage>, kRobotPictures.size()> pictures;
    };

    [[nodiscard]] RobotCrowdPart MakePart(MaterialPalette& palette,
                                          std::size_t part);

    std::filesystem::path directory_;
    RobotCatalogue catalogue_;
    std::vector<Loaded> loaded_;
    std::optional<SkinnedModelData> clips_;
    std::map<std::string, RobotPartTier> tiers_;
    std::vector<bool> built_;
    std::vector<float> clipSeconds_;
    std::vector<std::string> clipNames_;
    std::vector<std::vector<glm::vec3>> fistWays_;
    std::unique_ptr<RobotCrowds> crowds_;
    std::optional<RobotLookBook> looks_;
    std::vector<RobotPicturePart> pictureParts_;
    std::unique_ptr<RobotPictures> pictures_;
    std::size_t next_{};
};

}  // namespace mechapunk
