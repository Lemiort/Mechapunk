#pragma once

// The robot assets from disk to the crowds (task T033, REQ-281): the part
// files, the clips and the half-size pictures are read on NEE's loader
// workers, and the meshes and textures are made a few parts a frame, so the
// loading screen keeps moving (FR-026). A file that fails is logged and its
// part left out; without the catalogue or the clips there is no store, and
// the game runs without it (FR-029).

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
#include "Texture.hpp"

namespace mechapunk {

class MaterialPalette;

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

private:
    // A part's four pictures: base colour, normal, ORM, emissive.
    struct Loaded {
        std::optional<RobotPartFile> file;
        std::optional<DecodedImage> pictures[4];
    };

    [[nodiscard]] RobotCrowdPart MakePart(MaterialPalette& palette,
                                          std::size_t part);

    RobotCatalogue catalogue_;
    std::vector<Loaded> loaded_;
    std::optional<SkinnedModelData> clips_;
    std::map<std::string, RobotPartTier> tiers_;
    std::vector<bool> built_;
    std::vector<float> clipSeconds_;
    std::vector<std::string> clipNames_;
    std::unique_ptr<RobotCrowds> crowds_;
    std::optional<RobotLookBook> looks_;
    std::size_t next_{};
};

}  // namespace mechapunk
