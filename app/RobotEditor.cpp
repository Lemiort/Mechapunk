// REQ-293
#include "RobotEditor.hpp"

#include <spdlog/spdlog.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <exception>
#include <expected>
#include <random>
#include <span>
#include <stdexcept>
#include <thread>

#include "MeshInstanceRenderer.hpp"
#include "ModelLoader.hpp"
#include "ObjectLevels.hpp"
#include "ObjectList.hpp"
#include "imgui.h"

namespace mechapunk {
namespace {

constexpr std::array<const char*, kRobotSlots> kSlotNames{"face",      "jaw",        "ears", "torso", "arms",
                                                          "left hand", "right hand", "legs", "hair"};
constexpr std::array<const char*, 4> kStyleNames{"Standard", "Heavy", "Light", "Feminine"};
constexpr std::array<const char*, 18> kActNames{"stand", "walk",  "sit",    "lie", "talk",  "talk seated",
                                                "agree", "refuse", "use", "reach", "fix",  "type",
                                                "play",  "drink", "dance", "fold arms", "phone", "look"};
constexpr std::array kActs{RobotAct::Standing, RobotAct::Walking,       RobotAct::Sitting,  RobotAct::Lying,
                           RobotAct::Talking,  RobotAct::TalkingSeated, RobotAct::Agreeing, RobotAct::Refusing,
                           RobotAct::Using,    RobotAct::Reaching,      RobotAct::Fixing,   RobotAct::Typing,
                           RobotAct::Playing,  RobotAct::Drinking,      RobotAct::Dancing,  RobotAct::Folding,
                           RobotAct::Phoning,  RobotAct::Looking};

// The design of that name in `slot`, or the empty one.
std::string_view HeadDesign(const RobotCatalogueOutfit& outfit, sim::WardrobeSlot slot) {
    for (const sim::Design& design : sim::Designs()) {
        if (design.slot == slot &&
            std::ranges::contains(outfit.parts, std::string{design.name}, &RobotCataloguePiece::part)) {
            // Every outfit lists the first ears; one with the second pair
            // lists both.
            if (slot != sim::WardrobeSlot::Ears || design.name == "Body_Ears1") {
                return design.name;
            }
        }
    }
    return slot == sim::WardrobeSlot::Ears ? std::string_view{"Body_Ears0"} : std::string_view{};
}

}  // namespace

RobotEditor::RobotEditor(RenderAssets& assets, float unitsPerMeter, std::filesystem::path directory)
    : assets_(assets), unitsPerMeter_(unitsPerMeter), directory_(std::move(directory)) {}

bool RobotEditor::Ready() {
    if (read_) {
        return problem_.empty();
    }
    read_ = true;
    auto catalogue = ReadRobotCatalogue(directory_ / "catalogue.json");
    if (!catalogue) {
        problem_ = "No robots: " + catalogue.error();
    } else {
        catalogue_ = std::move(*catalogue);
        try {
            SkinnedModelData clips = LoadSkinnedModelData((directory_ / "clips.glb").string());
            animations_ = std::move(clips.animations);
            standIn_ = std::make_unique<Mesh>(
                gsl_lite::not_null<std::shared_ptr<Material>>(
                    std::make_shared<Material>(*assets_.palette->Get(glm::vec3{1.0F}, Finish::Satin))),
                std::move(clips.mesh));
            if (animations_->clips.empty()) {
                throw std::runtime_error("clips.glb has no clip");
            }
            clips_ = std::make_unique<BakedClips>(*animations_, *standIn_);
        } catch (const std::exception& error) {
            problem_ = std::string{"No robots: "} + error.what();
        }
    }
    if (!problem_.empty()) {
        spdlog::error("{}", problem_);
        return false;
    }
    looks_.emplace(catalogue_, std::vector<bool>(catalogue_.parts.size(), true));
    return true;
}

RobotChoice RobotEditor::OutfitChoice(std::size_t index) {
    const sim::Outfit& outfit = sim::Outfits().at(index);
    std::array<std::string_view, 4> head{"Body_Face0", "Body_Jaw0", "Body_Ears0", ""};
    if (Ready() && catalogue_.outfits) {
        const std::string_view style = kStyleNames.at(static_cast<std::size_t>(outfit.style));
        for (const RobotCatalogueOutfit& listed : *catalogue_.outfits) {
            if (listed.style == style && listed.suit == outfit.suit->name) {
                using enum sim::WardrobeSlot;
                head = {HeadDesign(listed, Face), HeadDesign(listed, Jaw), HeadDesign(listed, Ears),
                        HeadDesign(listed, Hair)};
            }
        }
    }
    return ChoiceOf(outfit.style, *outfit.suit, head[0], head[1], head[2], head[3]);
}

void RobotEditor::Request(std::size_t number) {
    if (parts_.contains(number)) {
        return;
    }
    Part& part = parts_[number];
    const RobotCataloguePart& entry = catalogue_.parts[number];
    // The map never moves its values, and the loader is gone before them.
    const auto enqueue = [this, &part](const std::string& label, auto read, auto keep) {
        ++part.pending;
        using Result = std::expected<std::invoke_result_t<decltype(read)>, std::exception_ptr>;
        loader_.Enqueue(label, std::move(read), [&part, label, keep = std::move(keep)](Result result) mutable {
            --part.pending;
            if (result) {
                keep(std::move(*result));
                return;
            }
            try {
                std::rethrow_exception(result.error());
            } catch (const std::exception& error) {
                spdlog::error("missing file: {} ({})", label, error.what());
            }
        });
    };
    const std::filesystem::path file = directory_ / entry.file;
    const std::size_t joints = catalogue_.joints.size();
    enqueue(
        file.string(),
        [file, joints] {
            auto read = ReadRobotPartFile(file, joints);
            if (!read) {
                throw std::runtime_error(read.error());
            }
            return std::move(*read);
        },
        [&part](RobotPartFile read) { part.file = std::move(read); });
    for (std::size_t kind = 0; kind < kRobotPictures.size(); ++kind) {
        const std::string name = entry.name + kRobotPictures[kind].suffix;
        if (!entry.pictures || !std::ranges::contains(*entry.pictures, name)) {
            continue;
        }
        // The full size: the viewer looks from close by.
        const std::string path = (directory_ / name).string();
        enqueue(
            path,
            [path, space = kRobotPictures[kind].space] {
                auto image = DecodeImage(path, space);
                if (!image) {
                    throw std::runtime_error("cannot decode");
                }
                return std::move(*image);
            },
            [&part, kind](DecodedImage image) { part.pictures[kind] = std::move(image); });
    }
}

void RobotEditor::Poll() {
    loader_.Poll(16);
    for (auto& [number, part] : parts_) {
        if (part.built || part.pending > 0) {
            continue;
        }
        part.built = true;
        RobotTextures textures;
        for (std::size_t kind = 0; kind < textures.size(); ++kind) {
            if (std::optional<DecodedImage>& image = part.pictures[kind]) {
                textures[kind] = std::make_shared<Texture2D>(std::move(*image));
                image.reset();
            }
        }
        const RobotCataloguePart& entry = catalogue_.parts[number];
        part.material = MakeRobotMaterial(*assets_.palette, entry, textures);
        if (part.file) {
            part.fits = MakeRobotFits(entry, *part.file, catalogue_.joints, animations_->skeleton);
            part.file.reset();
        }
    }
}

bool RobotEditor::Loading() {
    Poll();
    return std::ranges::any_of(parts_, [](const auto& part) { return !part.second.built; });
}

RobotEditor::Drawn* RobotEditor::DrawnOf(const RobotPiece& piece) {
    const auto found = drawn_.find({piece.part, piece.fit});
    if (found != drawn_.end()) {
        return &found->second;
    }
    const auto part = parts_.find(piece.part);
    if (part == parts_.end() || !part->second.built || piece.fit >= part->second.fits.size()) {
        return nullptr;
    }
    Drawn made;
    made.mesh = std::make_unique<Mesh>(gsl_lite::not_null<std::shared_ptr<Material>>(part->second.material),
                                       Held(part->second.fits[piece.fit]));
    const std::array<std::shared_ptr<const Material>, 1> materials{part->second.material};
    made.group = std::make_unique<InstanceGroup>(*made.mesh, materials, *clips_);
    return &drawn_.emplace(std::pair{piece.part, piece.fit}, std::move(made)).first->second;
}

ModelData RobotEditor::Held(const ModelData& fit) const {
    ModelData model = fit;
    if (held_ != kLevelAsInGame) {
        HoldLevel(model, held_);
    }
    return model;
}

bool RobotEditor::Complete() {
    Poll();
    return !pieces_.empty() &&
           std::ranges::all_of(pieces_, [this](const RobotPiece& piece) { return DrawnOf(piece) != nullptr; });
}

std::string RobotEditor::NothingAt(int level) const {
    std::string names;
    for (const RobotPiece& piece : pieces_) {
        const auto part = parts_.find(piece.part);
        if (part == parts_.end() || piece.fit >= part->second.fits.size() ||
            HasTrianglesAt(part->second.fits[piece.fit], level)) {
            continue;
        }
        names += (names.empty() ? "" : ", ") + DesignName(catalogue_.parts[piece.part].name);
    }
    return names;
}

void RobotEditor::Show(const RobotState& state, int held) {
    // A level is held by the meshes, so another one makes them again.
    if (held != held_) {
        drawn_.clear();
        held_ = held;
    }
    state_ = state;
    pieces_.clear();
    if (!Ready()) {
        return;
    }
    pieces_ = looks_->PiecesOf(state.choice);
    for (const RobotPiece& piece : pieces_) {
        Request(piece.part);
    }
}

void RobotEditor::Submit(RenderQueue& queue, const Camera& camera, float seconds) {
    if (!Ready()) {
        return;
    }
    Poll();
    const auto clip = std::ranges::find(animations_->clips, RobotClipName(state_.act), &AnimationClip::name);
    const auto number =
        clip == animations_->clips.end() ? 0U : static_cast<std::uint32_t>(clip - animations_->clips.begin());
    const float duration = animations_->clips[number].durationSeconds;
    const float at = duration <= 0.0F ? 0.0F
                     : state_.playing ? std::fmod(seconds, duration)
                                      : state_.moment * duration;
    const GroupInstance instance{.position = {0.0F, 0.0F, 0.0F},
                                 .scale = unitsPerMeter_,
                                 .clip = number,
                                 .startSeconds = at};
    const float pixelsPerUnit = LodSettings::FromCamera(camera, 1.0F).pixelsPerUnit;
    // One height for the whole robot, as the crowds of the game take it.
    std::optional<float> height;
    for (const RobotPiece& piece : pieces_) {
        Drawn* drawn = DrawnOf(piece);
        if (drawn == nullptr) {
            continue;
        }
        // Parts too small to see are left out, as in the game.
        if (!height) {
            // The engine picks levels by the robot's standing height.
            height = RobotHeightPixels({.cameraPosition = camera.GetPos(),
                                        .pixelsPerUnit = pixelsPerUnit,
                                        .sphereCenter = drawn->group->GetSphereCenter(),
                                        .sphereRadius = drawn->group->GetSphereRadius(),
                                        .boundsHeight = kRobotHeight,
                                        .scale = unitsPerMeter_},
                                       {});
        }
        // A held level draws every part, the game's own rule leaves some out.
        if (held_ == kLevelAsInGame && !RobotPartDrawn(RobotPartTierOf(catalogue_.parts[piece.part].name), *height)) {
            continue;
        }
        drawn->group->Update(std::span{&instance, 1});
        queue.SubmitInstances(*drawn->group, 0.0F);
    }
    drawnLevel_ = held_ == kLevelAsInGame ? RobotLevelAtHeight(height.value_or(0.0F)) : held_;
}

bool RobotEditor::Panel(RobotState& state) {
    if (!Ready()) {
        ImGui::TextWrapped("%s", problem_.c_str());
        return false;
    }
    bool changed = false;
    if (Loading()) {
        const AsyncAssetLoader::Status status = loader_.GetStatus();
        ImGui::Text("loading %zu of %zu files", status.done, status.total);
    }
    const RobotVerdict verdict = JudgeRobot(state.choice);
    if (verdict.GameHasIt()) {
        ImGui::TextWrapped("The game has this look.");
    } else {
        ImGui::TextWrapped("No robot of the game looks like this:");
        const std::array reasons{std::pair{verdict.mixedStyles, "body parts of different styles"},
                                 std::pair{verdict.partMissing, "a part is missing"},
                                 std::pair{verdict.noSuit, "the clothes are no suit of this style"},
                                 std::pair{verdict.hairHidden, "the suit hides the hair"},
                                 std::pair{verdict.notForNewRobots, "new robots do not get this suit"}};
        for (const auto& [holds, reason] : reasons) {
            if (holds) {
                ImGui::BulletText("%s", reason);
            }
        }
        // Clothes were cut for the outfits only (research.md R7).
        if (verdict.mixedStyles || verdict.noSuit) {
            ImGui::TextWrapped("Clothes may cut into each other or leave gaps.");
        }
    }

    int act = static_cast<int>(std::ranges::find(kActs, state.act) - kActs.begin());
    for (int index = 0; index < static_cast<int>(kActs.size()); ++index) {
        if (index % 6 != 0) {
            ImGui::SameLine();
        }
        if (ImGui::RadioButton(kActNames.at(static_cast<std::size_t>(index)), &act, index)) {
            state.act = kActs.at(static_cast<std::size_t>(index));
            changed = true;
        }
    }
    changed |= ImGui::Checkbox("playing", &state.playing);
    if (!state.playing) {
        changed |= ImGui::SliderFloat("moment", &state.moment, 0.0F, 1.0F, "%.2f", ImGuiSliderFlags_AlwaysClamp);
    }

    if (ImGui::CollapsingHeader("Start from")) {
        if (ImGui::BeginCombo("outfit", "choose")) {
            for (std::size_t index = 0; index < sim::Outfits().size(); ++index) {
                const sim::Outfit& outfit = sim::Outfits()[index];
                const std::string label = std::string{kStyleNames.at(static_cast<std::size_t>(outfit.style))} + " " +
                                          std::string{outfit.suit->name};
                if (ImGui::Selectable(label.c_str())) {
                    state.choice = OutfitChoice(index);
                    changed = true;
                }
            }
            ImGui::EndCombo();
        }
        const auto take = [&](std::uint64_t seed, std::uint64_t robot) {
            const sim::Look look = sim::ChooseLook(seed, robot);
            state.choice = ChoiceOf(look.outfit->style, *look.outfit->suit, look.face, look.jaw, look.ears, look.hair);
            changed = true;
        };
        if (ImGui::Button("random look")) {
            static std::mt19937_64 random{std::random_device{}()};
            take(random(), 1);
        }
        ImGui::InputInt("city seed", &state.seed);
        ImGui::InputInt("robot number", &state.number);
        state.seed = std::max(state.seed, 1);
        state.number = std::max(state.number, 1);
        if (ImGui::Button("the city's robot")) {
            take(static_cast<std::uint64_t>(state.seed), static_cast<std::uint64_t>(state.number));
        }
    }

    if (ImGui::CollapsingHeader("Body", ImGuiTreeNodeFlags_DefaultOpen)) {
        for (std::size_t slot = 0; slot < kRobotSlots; ++slot) {
            std::string_view& chosen = state.choice.slots[slot];
            const std::string shown = chosen.empty() ? "none" : DesignName(chosen);
            if (!chosen.empty()) {
                ImGui::PushID(static_cast<int>(slot));
                if (ImGui::SmallButton("item")) {
                    opened_ = chosen;
                }
                ImGui::PopID();
                ImGui::SameLine();
            }
            if (!ImGui::BeginCombo(kSlotNames.at(slot), shown.c_str())) {
                continue;
            }
            if (ImGui::Selectable("none", chosen.empty())) {
                chosen = {};
                changed = true;
            }
            for (const sim::Design& design : sim::Designs()) {
                if (design.slot && static_cast<std::size_t>(*design.slot) == slot &&
                    ImGui::Selectable(DesignName(design.name).c_str(), design.name == chosen)) {
                    chosen = design.name;
                    changed = true;
                }
            }
            ImGui::EndCombo();
        }
    }

    if (ImGui::CollapsingHeader("Clothes")) {
        std::vector<std::string_view>& garments = state.choice.garments;
        for (const sim::Design& design : sim::Designs()) {
            if (design.slot) {
                continue;
            }
            bool worn = std::ranges::contains(garments, design.name);
            if (ImGui::Checkbox(DesignName(design.name).c_str(), &worn)) {
                if (worn) {
                    garments.push_back(design.name);
                } else {
                    std::erase(garments, design.name);
                }
                changed = true;
            }
            if (worn) {
                ImGui::SameLine();
                ImGui::PushID(design.name.data());
                if (ImGui::SmallButton("item")) {
                    opened_ = design.name;
                }
                ImGui::PopID();
            }
        }
    }
    return changed;
}

}  // namespace mechapunk
