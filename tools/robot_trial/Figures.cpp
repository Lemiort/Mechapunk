// REQ-277
#include "Figures.hpp"

#include <array>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <iterator>
#include <map>
#include <numbers>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include <glm/ext/matrix_transform.hpp>
#include <glm/trigonometric.hpp>
#include <glaze/glaze.hpp>

#include "ModelSet.hpp"
#include "Props.hpp"
#include "RobotAssets.hpp"
#include "RobotCrowds.hpp"
#include "Texture.hpp"

namespace mechapunk::trial {

// What the trial reads of the catalogue beyond RobotCatalogue (RobotAssets):
// the outfits its robots wear and the designs that give a part its tier.
struct OutfitPieceJson {
    std::string part;
    std::string fit;
};
struct OutfitJson {
    std::vector<OutfitPieceJson> parts;
};
struct PartGlowJson {
    std::string name;
    float emissiveStrength{};
};
struct OutfitsJson {
    std::vector<PartGlowJson> parts;
    std::vector<OutfitJson> outfits;
    std::map<std::string, std::vector<std::string>> designs;
};

namespace {

// A number in [0, 1) of the robot and `salt`, the same on every run.
float Chance(std::size_t index, std::uint32_t salt) {
    std::uint32_t hash =
        static_cast<std::uint32_t>(index) * 2654435761U + salt * 40503U;
    hash ^= hash >> 15U;
    hash *= 2246822519U;
    hash ^= hash >> 13U;
    return static_cast<float>(hash % 65536U) / 65536.0F;
}

float HeadingOf(std::size_t index) {
    return 2.0F * std::numbers::pi_v<float> * Chance(index, 1);
}

class BoxFigures final : public Figures {
public:
    BoxFigures(RenderAssets& assets, std::size_t robots)
        : assets_(assets), robots_(robots) {
        meshes_.Load(assets_.ground, "robot", PartMeshName);
    }

    // The boxes and models of CityView::SubmitModel, one draw item a piece.
    void Submit(RenderQueue& queue, const glm::vec3& /*cameraPosition*/,
                float /*pixelsPerUnit*/, float seconds) override {
        constexpr glm::vec3 kUp{0.0F, 1.0F, 0.0F};
        constexpr glm::vec3 kSide{1.0F, 0.0F, 0.0F};
        for (std::size_t robot = 0; robot < robots_; ++robot) {
            const bool walking = Chance(robot, 2) < 0.6F;
            const glm::vec3 accent{Chance(robot, 3), Chance(robot, 4), 0.6F};
            const float yaw = HeadingOf(robot);
            const glm::mat4 base = glm::rotate(
                glm::translate(glm::mat4(1.0F), PlaceOf(robot, robots_)), yaw,
                kUp);
            for (const PropPart& piece : RobotFigure(
                     walking ? Pose::Walking : Pose::Standing,
                     4.0F * seconds + 6.0F * Chance(robot, 5), accent)) {
                const glm::mat4 joint = glm::rotate(
                    glm::translate(base, piece.pivot * kScale),
                    glm::radians(piece.angleX), kSide);
                Transform transform{
                    .position = glm::vec3(
                        joint * glm::vec4(piece.base * kScale, 1.0F)),
                    .rotationDegrees = {piece.angleX, glm::degrees(yaw), 0.0F},
                    .scale = piece.size * kScale};
                const glm::vec3 color = piece.tinted ? accent : piece.color;
                const auto material =
                    piece.glows
                        ? assets_.palette->GetGlowing(color, color,
                                                      piece.finish)
                        : assets_.palette->Get(color, piece.finish);
                const auto index = static_cast<std::size_t>(piece.mesh);
                if (const Mesh* mesh = meshes_.meshes.at(index).get()) {
                    transform.scale /= meshes_.sizes.at(index);
                    queue.SubmitOpaqueMesh(*mesh, transform, material);
                } else {
                    queue.SubmitOpaqueMesh(*assets_.cube, transform, material);
                }
            }
        }
    }

private:
    RenderAssets& assets_;
    std::size_t robots_;
    ModelSet<PartMesh, kPartMeshes> meshes_;
};

class PartFigures final : public Figures {
public:
    PartFigures(RenderAssets& assets, std::size_t robots,
                const std::filesystem::path& directory)
        : robots_(robots) {
        SkinnedModelData clips =
            LoadSkinnedModelData((directory / "clips.glb").string());
        if (clips.animations.clips.empty()) {
            throw std::runtime_error("clips.glb has no clip");
        }
        for (const AnimationClip& clip : clips.animations.clips) {
            durations_.push_back(clip.durationSeconds);
        }
        const auto catalogue =
            ReadRobotCatalogue(directory / "catalogue.json");
        if (!catalogue) {
            throw std::runtime_error("catalogue.json " + catalogue.error());
        }
        const OutfitsJson outfits = ReadOutfits(directory / "catalogue.json");

        std::map<std::string, RobotPartTier> tiers;
        for (const auto& [design, names] : outfits.designs) {
            for (const std::string& name : names) {
                tiers[name] = RobotPartTierOf(design);
            }
        }
        std::map<std::string, float> glows;
        for (const PartGlowJson& part : outfits.parts) {
            glows[part.name] = part.emissiveStrength;
        }
        std::vector<RobotCrowdPart> parts;
        std::map<std::pair<std::string, std::string>, RobotPiece> pieces;
        for (const RobotCataloguePart& entry : catalogue->parts) {
            const auto file = ReadRobotPartFile(directory / entry.file,
                                                catalogue->joints.size());
            if (!file) {
                throw std::runtime_error(entry.file + " " + file.error());
            }
            auto models = BuildRobotFitModels(*file, catalogue->joints,
                                              clips.animations.skeleton);
            if (!models) {
                throw std::runtime_error(entry.file + ": " + models.error());
            }
            if (models->size() != entry.fits.size()) {
                throw std::runtime_error(entry.file +
                                         " has another number of fits than "
                                         "the catalogue");
            }
            for (std::size_t fit = 0; fit < entry.fits.size(); ++fit) {
                pieces[{entry.name, entry.fits[fit]}] = {
                    static_cast<std::uint16_t>(parts.size()),
                    static_cast<std::uint16_t>(fit)};
            }
            const auto tier = tiers.find(entry.name);
            parts.push_back(
                {.fits = std::move(*models),
                 .tier = tier != tiers.end() ? tier->second
                                             : RobotPartTierOf(entry.name),
                 .material = MaterialOf(assets, directory, entry.name,
                                        glows[entry.name], parts.size())});
        }
        for (const OutfitJson& outfit : outfits.outfits) {
            std::vector<RobotPiece> look;
            for (const OutfitPieceJson& piece : outfit.parts) {
                const auto found = pieces.find({piece.part, piece.fit});
                if (found == pieces.end()) {
                    throw std::runtime_error("an outfit wears " + piece.part +
                                             " " + piece.fit +
                                             ", which no part has");
                }
                look.push_back(found->second);
            }
            looks_.push_back(std::move(look));
        }
        if (looks_.empty()) {
            throw std::runtime_error("catalogue.json has no outfit");
        }
        crowds_ = std::make_unique<RobotCrowds>(
            std::move(parts), std::move(clips.mesh), clips.animations);
        drawn_.resize(robots_);
        for (std::size_t robot = 0; robot < robots_; ++robot) {
            drawn_[robot] = {
                .id = robot + 1,
                .look = looks_[robot % looks_.size()],
                .place = PlaceOf(robot, robots_),
                .heading = HeadingOf(robot),
                .clip = static_cast<std::uint32_t>(robot % durations_.size())};
        }
    }

    void Submit(RenderQueue& queue, const glm::vec3& cameraPosition,
                float pixelsPerUnit, float seconds) override {
        for (std::size_t robot = 0; robot < robots_; ++robot) {
            const float duration = durations_[drawn_[robot].clip];
            drawn_[robot].clipSeconds =
                duration > 0.0F
                    ? std::fmod(seconds + duration * Chance(robot, 5), duration)
                    : 0.0F;
        }
        crowds_->Update(drawn_, cameraPosition, pixelsPerUnit, kScale);
        crowds_->Submit(queue);
    }

    [[nodiscard]] std::size_t CrowdCount() const override {
        return crowds_->CrowdCount();
    }

private:
    static OutfitsJson ReadOutfits(const std::filesystem::path& path) {
        std::ifstream file(path, std::ios::binary);
        const std::string text((std::istreambuf_iterator<char>(file)),
                               std::istreambuf_iterator<char>());
        OutfitsJson json;
        if (const auto error = glz::read<glz::opts{
                .error_on_unknown_keys = false}>(json, text)) {
            throw std::runtime_error("catalogue.json: " +
                                     glz::format_error(error, text));
        }
        return json;
    }

    // The part's half-size pictures if there are any, else a colour of its own.
    static std::shared_ptr<Material> MaterialOf(
        RenderAssets& assets, const std::filesystem::path& directory,
        const std::string& name, float glow, std::size_t part) {
        const auto load = [&](const char* map, ColorSpace space) {
            const auto path = directory / "half" / (name + "_" + map + ".jpg");
            std::shared_ptr<Texture2D> texture;
            if (std::filesystem::exists(path)) {
                texture = std::make_shared<Texture2D>();
                if (!texture->Load(path.string(), space)) {
                    throw std::runtime_error("cannot load " + path.string());
                }
            }
            return texture;
        };
        const auto base = load("BaseColor", ColorSpace::Srgb);
        const glm::vec3 color =
            base ? glm::vec3{1.0F}
                 : glm::vec3{0.3F + 0.6F * Chance(part, 6),
                             0.3F + 0.6F * Chance(part, 7),
                             0.3F + 0.6F * Chance(part, 8)};
        auto material = std::make_shared<Material>(
            *assets.palette->Get(color, Finish::Satin));
        if (base) {
            material->SetBaseColorTexture(base);
        }
        if (auto normal = load("Normal", ColorSpace::Linear)) {
            material->SetNormalTexture(std::move(normal));
        }
        if (const auto orm = load("ORM", ColorSpace::Linear)) {
            material->SetOcclusionTexture(orm);
            material->SetMetallicRoughnessTexture(orm);
            material->SetMetallic(1.0F);
            material->SetRoughness(1.0F);
        }
        if (auto emissive = load("Emissive", ColorSpace::Srgb)) {
            // The palette's glow of white is the game's strength of a light.
            const auto white = assets.palette->GetGlowing(
                glm::vec3{1.0F}, glm::vec3{1.0F}, Finish::Satin);
            material->SetEmissiveColor(white->GetEmissiveColor() * glow);
            material->SetEmissiveTexture(std::move(emissive));
        }
        return material;
    }
    std::size_t robots_;
    std::vector<float> durations_;
    std::vector<std::vector<RobotPiece>> looks_;
    std::vector<RobotToDraw> drawn_;
    std::unique_ptr<RobotCrowds> crowds_;
};

}  // namespace

glm::vec3 PlaceOf(std::size_t index, std::size_t count) {
    const auto columns = static_cast<std::size_t>(
        std::ceil(std::sqrt(static_cast<double>(count))));
    const float half = 0.5F * static_cast<float>(columns);
    return glm::vec3{static_cast<float>(index % columns) - half, 0.0F,
                     static_cast<float>(index / columns) - half} *
           (kSpacing * kScale);
}

std::unique_ptr<Figures> MakeBoxFigures(RenderAssets& assets,
                                        std::size_t robots) {
    return std::make_unique<BoxFigures>(assets, robots);
}

std::unique_ptr<Figures> MakePartFigures(
    RenderAssets& assets, std::size_t robots,
    const std::filesystem::path& directory) {
    return std::make_unique<PartFigures>(assets, robots, directory);
}

}  // namespace mechapunk::trial
