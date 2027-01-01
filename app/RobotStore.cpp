// REQ-281
#include "RobotStore.hpp"

#include <spdlog/spdlog.h>

#include <algorithm>
#include <array>
#include <exception>
#include <expected>
#include <stdexcept>
#include <type_traits>
#include <utility>

#include "ColorSpace.hpp"
#include "GameRenderer.hpp"
#include "Mesh.hpp"
#include "RobotHand.hpp"

namespace mechapunk {
namespace {

// One loader task whose failure is logged and otherwise ignored.
template <typename Task, typename Store>
void EnqueueOptional(AsyncAssetLoader& loader, const std::string& path,
                     Task task, Store store) {
    loader.Enqueue(path, std::move(task),
                   [path, store = std::move(store)](
                       std::expected<std::invoke_result_t<Task>,
                                     std::exception_ptr>
                           result) mutable {
                       if (result) {
                           store(std::move(*result));
                           return;
                       }
                       try {
                           std::rethrow_exception(result.error());
                       } catch (const std::exception& error) {
                           spdlog::warn("Robot asset '{}' failed ({})", path,
                                        error.what());
                       }
                   });
}

}  // namespace

std::shared_ptr<Material> MakeRobotMaterial(MaterialPalette& palette, const RobotCataloguePart& part,
                                            const RobotTextures& textures) {
    auto material = std::make_shared<Material>(*palette.Get(glm::vec3{1.0F}, Finish::Satin));
    for (std::size_t kind = 0; kind < textures.size(); ++kind) {
        if (textures[kind]) {
            SetRobotPicture(*material, kind, textures[kind]);
        }
    }
    if (textures[2]) {
        material->SetMetallic(1.0F);
        material->SetRoughness(1.0F);
    }
    if (textures[3]) {
        // The palette's glow of white is the game's strength of a light.
        const auto white = palette.GetGlowing(glm::vec3{1.0F}, glm::vec3{1.0F}, Finish::Satin);
        material->SetEmissiveColor(white->GetEmissiveColor() * part.emissiveStrength.value_or(0.0F));
    }
    return material;
}

std::vector<ModelData> MakeRobotFits(const RobotCataloguePart& part, const RobotPartFile& file,
                                     std::span<const std::string> joints, const Skeleton& skeleton) {
    auto models = BuildRobotFitModels(file, joints, skeleton);
    if (!models) {
        spdlog::warn("Robot part '{}': {}", part.name, models.error());
    } else if (models->size() != part.fits.size()) {
        spdlog::warn("Robot part '{}' has another number of fits than the catalogue", part.name);
    } else {
        return std::move(*models);
    }
    return {};
}

std::optional<std::size_t> RobotStore::ClipIndex(std::string_view name) const {
    const auto found = std::ranges::find(clipNames_, name);
    if (found == clipNames_.end()) {
        return std::nullopt;
    }
    return static_cast<std::size_t>(found - clipNames_.begin());
}

std::shared_ptr<RobotStore> RobotStore::Enqueue(
    AsyncAssetLoader& loader, const std::filesystem::path& directory) {
    auto catalogue = ReadRobotCatalogue(directory / "catalogue.json");
    if (!catalogue) {
        spdlog::warn("Robot catalogue: {}", catalogue.error());
        return nullptr;
    }
    auto store = std::make_shared<RobotStore>();
    store->directory_ = directory;
    store->catalogue_ = std::move(*catalogue);
    store->loaded_.resize(store->PartCount());
    store->built_.resize(store->PartCount());
    if (store->catalogue_.designs) {
        for (const auto& [design, parts] : *store->catalogue_.designs) {
            for (const std::string& part : parts) {
                store->tiers_[part] = RobotPartTierOf(design);
            }
        }
    }
    // The loader's callbacks point into the store, which its owner keeps
    // until the loader is gone.
    RobotStore* into = store.get();

    const std::string clips = (directory / "clips.glb").string();
    EnqueueOptional(
        loader, clips, [clips] { return LoadSkinnedModelData(clips); },
        [into](SkinnedModelData data) { into->clips_ = std::move(data); });

    for (std::size_t part = 0; part < store->PartCount(); ++part) {
        const RobotCataloguePart& entry = store->catalogue_.parts[part];
        const std::filesystem::path file = directory / entry.file;
        const std::size_t joints = store->catalogue_.joints.size();
        EnqueueOptional(
            loader, file.string(),
            [file, joints] {
                auto read = ReadRobotPartFile(file, joints);
                if (!read) {
                    throw std::runtime_error(read.error());
                }
                return std::move(*read);
            },
            [into, part](RobotPartFile read) {
                into->loaded_[part].file = std::move(read);
            });
        for (std::size_t kind = 0; kind < kRobotPictures.size(); ++kind) {
            const std::string name = entry.name + kRobotPictures[kind].suffix;
            // A part has the pictures its catalogue entry names, no others.
            if (!entry.pictures ||
                !std::ranges::contains(*entry.pictures, name)) {
                continue;
            }
            const std::string path = (directory / "half" / name).string();
            EnqueueOptional(
                loader, path,
                [path, space = kRobotPictures[kind].space] {
                    auto image = DecodeImage(path, space);
                    if (!image) {
                        throw std::runtime_error("cannot decode");
                    }
                    return std::move(*image);
                },
                [into, part, kind](DecodedImage image) {
                    into->loaded_[part].pictures[kind] = std::move(image);
                });
        }
    }
    return store;
}

RobotCrowdPart RobotStore::MakePart(MaterialPalette& palette,
                                    std::size_t part) {
    const RobotCataloguePart& entry = catalogue_.parts[part];
    Loaded& loaded = loaded_[part];
    RobotTextures textures;
    // A full-size picture has four times the pixels, of four bytes, and a
    // third more for its smaller copies.
    std::size_t fullBytes = 0;
    for (std::size_t kind = 0; kind < textures.size(); ++kind) {
        if (std::optional<DecodedImage>& image = loaded.pictures[kind]) {
            fullBytes += static_cast<std::size_t>(image->width) *
                         static_cast<std::size_t>(image->height) * 64 / 3;
            textures[kind] = std::make_shared<Texture2D>(std::move(*image));
        }
    }

    std::shared_ptr<Material> material = MakeRobotMaterial(palette, entry, textures);

    const auto tier = tiers_.find(entry.name);
    pictureParts_.push_back({.name = entry.name,
                             .material = material,
                             .half = std::move(textures),
                             .fullBytes = fullBytes});

    RobotCrowdPart made{.fits = {},
                        .tier = tier != tiers_.end()
                                    ? tier->second
                                    : RobotPartTierOf(entry.name),
                        .material = std::move(material),
                        .sharedFit = SharedFitOf(entry.name, entry.fits)};
    if (loaded.file) {
        made.fits = MakeRobotFits(entry, *loaded.file, catalogue_.joints,
                                  clips_->animations.skeleton);
        built_[part] = !made.fits.empty();
    }
    loaded = {};
    return made;
}

bool RobotStore::Build(MaterialPalette& palette, std::size_t count) {
    if (!clips_ || clips_->animations.clips.empty()) {
        return true;
    }
    if (!crowds_) {
        for (const AnimationClip& clip : clips_->animations.clips) {
            clipSeconds_.push_back(clip.durationSeconds);
            clipNames_.push_back(clip.name);
            fistWays_.push_back(JointWay(clips_->animations.skeleton, clip, kRobotFist));
        }
        crowds_ = std::make_unique<RobotCrowds>(
            std::make_shared<Material>(
                *palette.Get(glm::vec3{1.0F}, Finish::Satin)),
            std::move(clips_->mesh), clips_->animations);
    }
    for (; count > 0 && next_ < PartCount(); --count, ++next_) {
        crowds_->Add(MakePart(palette, next_));
    }
    if (next_ < PartCount()) {
        return false;
    }
    if (!looks_) {
        looks_.emplace(catalogue_, built_);
        pictures_ = std::make_unique<RobotPictures>(directory_,
                                                    std::move(pictureParts_));
    }
    return true;
}

}  // namespace mechapunk
