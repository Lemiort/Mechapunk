// REQ-260
// The viewer's window. A building from the building kit (BuildingKit.hpp) on
// its lot of 1 m tiles, with every parameter of its generation in the UI, lit
// by day or night and cut open at any floor; and any other object of the list
// (ObjectList.hpp), alone on the ground.

#include <glad/gl.h>
// glad goes first
#include <GLFW/glfw3.h>
#include <spdlog/spdlog.h>

#include <algorithm>
#include <array>
#include <cctype>
#include <chrono>
#include <map>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <format>
#include <memory>
#include <string>
#include <thread>
#include <vector>

#include <glm/ext/matrix_transform.hpp>
#include <glm/matrix.hpp>
#include <glm/common.hpp>
#include <glm/ext/vector_float3.hpp>
#include <glm/trigonometric.hpp>

#include "BuildingKit.hpp"
#include "BuildingLab.hpp"
#include "KitLook.hpp"
#include "GameRenderer.hpp"
#include "InteriorWindowLook.hpp"
#include "BuildingLevel.hpp"
#include "FacadeLook.hpp"
#include "LabBuilding.hpp"
#include "LabLevels.hpp"
#include "ObjectLevels.hpp"
#include "LabLines.hpp"
#include "LabPanels.hpp"
#include "ImGuiOverlay.hpp"
#include "MeshBatch.hpp"
#include "ModelCache.hpp"
#include "ObjectPanels.hpp"
#include "SignAds.hpp"
#include "ObjectView.hpp"
#include "OrbitCamera.hpp"
#include "RenderQueue.hpp"
#include "Scene.hpp"
#include "Screenshot.hpp"
#include "SkyLights.hpp"
#include "CityView.hpp"
#include "UiTheme.hpp"
#include "UserData.hpp"
#include "imgui.h"

namespace {

using namespace mechapunk;
using glm::vec3;

// The game's scale: world units per meter.
constexpr float kS = 0.05F;
constexpr double kOrbitDegreesPerPixel = 0.25;
constexpr float kNearest = 0.5F * kS;  // The camera comes this close to its target.
constexpr float kInsidePitch = 42.0F;  // Down into an opened floor.
constexpr float kRollMetersPerSecond = 3.0F;

class Lab {
public:
    Lab(GLFWwindow& window, const ViewerOptions& options, std::chrono::steady_clock::time_point started)
        : window_(window), started_(started), renderer_(kViewerWidth, kViewerHeight),
          camera_(vec3{0.0F, 0.6F, 0.0F}, 5.0F, kNearest) {
        // The renderer's GL work as ordered steps (task AH5), run right
        // after construction while the context is current: a step that
        // throws is a required failure and propagates, as the
        // constructor's work did.
        for (const auto& step : renderer_.GlSteps()) {
            step.run();
        }
        renderer_.LoadFacades();
        // Sun, sky fill, and a light from the camera's side for the cutaway.
        // NEE enables shadows on every directional light it builds; only the
        // sun should cast one, or the two fills would drop a second shadow
        // beside the sun's, pointing a different way.
        scene_.AddDirectionalLight(DirectionalLight(0.0F, -1.0F, 0.0F, 0.0F, 0.0F, 0.0F, LightOn(1.0F)));
        DirectionalLight& skyFill =
            scene_.AddDirectionalLight(DirectionalLight(0.3F, -1.0F, 0.5F, 0.0F, 0.0F, 0.0F, LightOn(1.0F)));
        skyFill.SetShadowsEnabled(false);
        DirectionalLight& cutaway =
            scene_.AddDirectionalLight(DirectionalLight(-0.4F, -0.6F, -0.3F, 0.0F, 0.0F, 0.0F, LightOn(1.0F)));
        cutaway.SetShadowsEnabled(false);
        for (std::size_t kind = 0; kind < colors_.size(); ++kind) {
            colors_.at(kind) = PieceColor(static_cast<PieceKind>(kind));
        }
        glfwSetWindowUserPointer(&window_, this);
        glfwSetScrollCallback(&window_, [](GLFWwindow* window, double, double y) {
            if (auto* lab = static_cast<Lab*>(glfwGetWindowUserPointer(window)); lab != nullptr) {
                if (!lab->overlay_->WantsMouse()) {
                    lab->camera_.Zoom(static_cast<float>(y));
                }
            }
        });
        glfwSetFramebufferSizeCallback(&window_, [](GLFWwindow* window, int width, int height) {
            if (auto* lab = static_cast<Lab*>(glfwGetWindowUserPointer(window)); lab != nullptr) {
                lab->width_ = width;
                lab->height_ = height;
                if (width > 0 && height > 0) {
                    lab->renderer_.Resize(width, height);
                }
            }
        });
        glfwGetFramebufferSize(&window_, &width_, &height_);
        renderer_.Resize(width_, height_);
        overlay_ = std::make_unique<ImGuiOverlay>(window_, ImGuiOverlaySettings{.iniFile = UserDataFile("mechapunk-buildings-ui.ini")});
        theme::Apply();
        if (renderer_.Assets().windows != nullptr) {
            renderer_.Assets().windows->SetUnitsPerMeter(kS);
        }
        renderer_.Assets().palette->SetUnitsPerMeter(kS);
        objects_ = std::make_unique<ObjectView>(renderer_.Assets(), scene_, models_, kS);
        Regenerate();
        if (!options.object.empty()) {
            Open(options.object);
        }
    }
    ~Lab() {
        overlay_.reset();
        glfwSetWindowUserPointer(&window_, nullptr);
    }
    Lab(const Lab&) = delete;
    Lab& operator=(const Lab&) = delete;
    Lab(Lab&&) = delete;
    Lab& operator=(Lab&&) = delete;

    int Run() {
        bool first = true;
        while (glfwWindowShouldClose(&window_) == 0) {
            HandleMouse();
            if (width_ > 0 && height_ > 0) {
                overlay_->BeginFrame();
                DrawUi();
                if (dirty_ && object_ == nullptr) {
                    Regenerate();
                }
                Render();
                overlay_->Render();
                glfwSwapBuffers(&window_);
                if (first) {
                    first = false;
                    spdlog::info("first picture after {} ms", Milliseconds(started_));
                }
            }
            glfwPollEvents();
        }
        return EXIT_SUCCESS;
    }

    // One picture of every object offered, without a window; 1 when an object
    // drew nothing or a file was missing.
    int Pictures(const std::filesystem::path& folder) {
        std::filesystem::create_directories(folder);
        std::vector<std::string> empty;
        std::size_t taken = 0;
        for (const Object& object : Objects()) {
            if (!ObjectView::Offers(object)) {
                continue;
            }
            Pick(object);
            if (object.kind == ObjectKind::Design) {
                if (!DesignPictures(folder, object) ||
                    !LevelPictures(folder, std::format("{} - {}", GroupName(object.group), object.name))) {
                    return EXIT_FAILURE;
                }
                if (!objects_->Drew()) {
                    empty.push_back(std::format("{}/{}", GroupName(object.group), object.name));
                }
                ++taken;
                continue;
            }
            bool drew = object_ == nullptr ? built_ : objects_->Drew();
            if (object.kind == ObjectKind::Outfit) {
                while (objects_->Robot().Loading()) {
                    std::this_thread::sleep_for(std::chrono::milliseconds(1));
                }
                drew = objects_->Robot().Complete();
            }
            if (!drew) {
                empty.push_back(std::format("{}/{}", GroupName(object.group), object.name));
            }
            for (int frame = 0; frame < 2; ++frame) {
                Render();
            }
            std::string name = std::format("{} - {}", GroupName(object.group), object.name);
            std::ranges::replace_if(name, [](char c) { return c == '/' || c == ':' || c == '?'; }, '-');
            if (!Save(folder, name) || !LevelPictures(folder, name) ||
                (object_ == nullptr && p_.style == LabStyle::CityHall && !CivicPictures(folder, name))) {
                return EXIT_FAILURE;
            }
            if (taken++ == 0) {
                spdlog::info("first picture after {} ms", Milliseconds(started_));
            }
            glfwPollEvents();
        }
        spdlog::info("{} pictures in {}", taken, folder.string());
        for (const std::string& name : empty) {
            spdlog::error("drew nothing: {}", name);
        }
        for (const std::string& name : models_.Missing()) {
            spdlog::error("missing file: {}", name);
        }
        // A poster that did not load leaves its signs plain.
        bool posters = true;
        for (int poster = 0; poster < kSignAds; ++poster) {
            if (renderer_.Assets().palette->GetPoster(poster) == nullptr) {
                spdlog::error("missing file: the poster \"{}\"", SignAdName(poster));
                posters = false;
            }
        }
        return empty.empty() && models_.Missing().empty() && posters ? EXIT_SUCCESS : EXIT_FAILURE;
    }

private:
    [[nodiscard]] static long long Milliseconds(std::chrono::steady_clock::time_point since) {
        return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - since).count();
    }

    bool Save(const std::filesystem::path& folder, const std::string& name) const {
        glBindFramebuffer(GL_READ_FRAMEBUFFER, 0);
        const auto saved = SaveScreenshot(folder / (name + ".png"), width_, height_);
        if (!saved) {
            spdlog::error("{}", saved.error());
        }
        return saved.has_value();
    }

    // City Hall as the square sees it, by day and at night, and its side. REQ-304
    bool CivicPictures(const std::filesystem::path& folder, const std::string& name) {
        const OrbitCamera before = camera_;
        const float hour = hour_;
        for (const LabView& view : kCivicViews) {
            camera_.LookAlong(view.along);
            const bool inside = view.open >= 0;
            camera_.SetPitch(inside ? kInsidePitch : OrbitCamera::kMinPitch);
            hour_ = view.hour;
            glm::vec3 target = before.Target();
            if (inside) {
                target.y = static_cast<float>(view.open) * p_.floorHeight * kS;
            }
            building_.stage = inside ? BuildingStage::Open : BuildingStage::Finished;
            building_.openFloor = std::max(view.open, 0);
            Regenerate();
            camera_.Focus(target, before.Distance() * view.distance);
            Render();
            Render();
            if (!Save(folder, std::format("{} - {}", name, view.name))) {
                return false;
            }
        }
        building_ = {};
        Regenerate();
        hour_ = hour;
        camera_ = before;
        return true;
    }

    // The same view at each level the object has (REQ-294).
    bool LevelPictures(const std::filesystem::path& folder, const std::string& name) {
        const std::vector<std::string> levels = Levels().names;
        for (std::size_t level = 0; level < levels.size(); ++level) {
            HoldLevel(static_cast<int>(level));
            while (object_ != nullptr && object_->kind == ObjectKind::Outfit && objects_->Robot().Loading()) {
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
            }
            Render();
            Render();
            if (!Save(folder, std::format("{} - {}", name, levels.at(level)))) {
                return false;
            }
        }
        HoldLevel(kLevelAsInGame);
        return true;
    }

    void HoldLevel(int level) {
        state_.level = level;
        if (object_ != nullptr) {
            objects_->Show(*object_, state_);  // The camera stays.
        }
    }

    // What the level switch shows of the thing on screen.
    [[nodiscard]] LevelInfo Levels() const {
        if (object_ != nullptr) {
            return objects_->Levels();
        }
        LevelInfo info{.drawn = drawnLevel_, .meters = meters_};
        // A building going up or opened has one level, as in the game.
        info.names = BuildingLevelNames(HasLevels(), levels_.HasSimple());
        if (HasLevels()) {
            info.note = levels_.WhyNot();
            info.note += std::string{info.note.empty() ? "" : " "} +
                         "Colours changed here do not reach the facade tiles of the simple level.";
        }
        return info;
    }

    // A wireframe, like a building going up or opened, is one level.
    [[nodiscard]] bool HasLevels() const { return building_.stage == BuildingStage::Finished && !wireframe_; }

    // The level of the finished building the camera sees, or the one held.
    void MeasureBuilding() {
        vec3 low(0.0F);
        vec3 high(0.0F);
        for (const KitPiece& piece : pieces_) {
            low = glm::min(low, piece.minimum);
            high = glm::max(high, piece.maximum);
        }
        meters_ = DistanceToBox(camera_.MakeCamera(width_, height_).GetPos(), low * kS, high * kS) / kS;
        if (!HasLevels()) {
            drawnLevel_ = 0;
            gameLevel_.reset();
            return;
        }
        gameLevel_ = BuildingLevelAtDistance(meters_, gameLevel_, levels_.HasSimple());
        // A change of style may take the held level away.
        state_.level = std::min(state_.level, levels_.HasSimple() ? 2 : 1);
        drawnLevel_ = state_.level == kLevelAsInGame ? *gameLevel_ : state_.level;
    }

    // Front, back and from below (contracts/viewer-program.md).
    bool DesignPictures(const std::filesystem::path& folder, const Object& object) {
        const OrbitCamera before = camera_;
        constexpr std::array<const char*, 3> kViews{"front", "back", "below"};
        for (std::size_t view = 0; view < kViews.size(); ++view) {
            state_.upsideDown = view == 2;
            objects_->Show(object, state_);
            camera_.LookAlong(vec3{0.0F, 0.0F, view == 1 ? 1.0F : -1.0F});
            camera_.SetPitch(30.0F);
            Render();
            Render();
            glBindFramebuffer(GL_READ_FRAMEBUFFER, 0);
            const std::string name = std::format("{} - {} - {}.png", GroupName(object.group), object.name, kViews.at(view));
            if (const auto saved = SaveScreenshot(folder / name, width_, height_); !saved) {
                spdlog::error("{}", saved.error());
                return false;
            }
        }
        state_.upsideDown = false;
        camera_ = before;
        return true;
    }

    // Opens with the object named, or says why not.
    void Open(const std::string& name) {
        const std::vector<const Object*> found = FindObjects(name);
        if (found.size() == 1 && ObjectView::Offers(*found.front())) {
            Pick(*found.front());
            return;
        }
        note_ = found.empty()       ? std::format("There is no object \"{}\".", name)
                : found.size() == 1 ? std::format("The viewer cannot show \"{}\" yet.", name)
                                    : std::format("Two groups have \"{}\": say group/name.", name);
        spdlog::warn("{}", note_);
    }

    // Shows an object and aims the camera at it; a building style goes to the
    // building generator.
    void Pick(const Object& object) {
        const auto began = std::chrono::steady_clock::now();
        note_.clear();
        from_ = nullptr;
        state_.level = kLevelAsInGame;
        gameLevel_.reset();
        if (object.kind == ObjectKind::Building) {
            object_ = nullptr;
            objects_->Clear();
            const std::uint64_t seed = p_.seed;
            p_ = DefaultsOf(static_cast<LabStyle>(object.source));
            p_.seed = seed;
            Regenerate();
            vec3 low(0.0F);
            vec3 high(0.0F);
            for (const KitPiece& piece : pieces_) {
                low = glm::min(low, piece.minimum);
                high = glm::max(high, piece.maximum);
            }
            Aim(low, high);
        } else {
            object_ = &object;
            if (object.kind == ObjectKind::Outfit) {
                // The outfit picked, standing.
                state_.robot = {.choice = objects_->Robot().OutfitChoice(object.source),
                                .seed = state_.robot.seed,
                                .number = state_.robot.number};
            }
            objects_->Show(object, state_);
            Aim(objects_->Bounds().minimum, objects_->Bounds().maximum);
            if (!objects_->Drew()) {
                note_ = std::format("\"{}\" could not be read; the log says why.", object.name);
            }
        }
        spdlog::info("{}/{} shown in {} ms", GroupName(object.group), object.name, Milliseconds(began));
    }

    void Aim(vec3 low, vec3 high) {
        camera_.Focus((low + high) * 0.5F * kS, OrbitCamera::DistanceToSee(glm::length(high - low) * 0.5F * kS));
    }

    // From a part of the robot to the part as an item, and back to the robot
    // as it was left (FR-022).
    void MoveBetweenRobotAndItem(bool back) {
        if (back) {
            object_ = from_;
            from_ = nullptr;
            state_.level = fromLevel_;
            objects_->Show(*object_, state_);
            camera_ = fromCamera_;  // The view as it was left.
            return;
        }
        const std::string_view opened = objects_->Robot().TakeOpened();
        if (opened.empty()) {
            return;
        }
        for (const Object& object : Objects()) {
            if (object.kind == ObjectKind::Design && sim::Designs().at(object.source).name == opened) {
                const Object* robot = object_;
                const OrbitCamera view = camera_;
                const int level = state_.level;
                Pick(object);
                fromLevel_ = level;
                from_ = robot;
                fromCamera_ = view;
                return;
            }
        }
    }

    void HandleMouse() {
        double x = 0.0;
        double y = 0.0;
        glfwGetCursorPos(&window_, &x, &y);
        const bool down = glfwGetMouseButton(&window_, GLFW_MOUSE_BUTTON_LEFT) == GLFW_PRESS ||
                          glfwGetMouseButton(&window_, GLFW_MOUSE_BUTTON_RIGHT) == GLFW_PRESS;
        if (down && !dragging_) {
            pressOnUi_ = overlay_->WantsMouse();
        }
        if (down && dragging_ && !pressOnUi_) {
            camera_.Orbit(static_cast<float>(-(x - lastX_) * kOrbitDegreesPerPixel),
                          static_cast<float>((y - lastY_) * kOrbitDegreesPerPixel));
        }
        dragging_ = down;
        lastX_ = x;
        lastY_ = y;
        const bool keys = !overlay_->WantsKeyboard();
        const auto held = [&](int key) { return keys && glfwGetKey(&window_, key) == GLFW_PRESS; };
        const float step = 0.6F;
        float right = 0.0F;
        float forward = 0.0F;
        forward += held(GLFW_KEY_W) ? step : 0.0F;
        forward -= held(GLFW_KEY_S) ? step : 0.0F;
        right += held(GLFW_KEY_D) ? step : 0.0F;
        right -= held(GLFW_KEY_A) ? step : 0.0F;
        if (right != 0.0F || forward != 0.0F) {
            camera_.Pan(right, forward);
        }
    }

    // Changes report through these, so the building is made again.
    bool Changed(bool changed) {
        dirty_ = dirty_ || changed;
        return changed;
    }

    bool SliderInt(const char* label, int* value, int low, int high) {
        if (low >= high) {
            ImGui::Text("%s: %d (fixed by the style)", label, low);
            return false;
        }
        return Changed(ImGui::SliderInt(label, value, low, high));
    }

    // The block under the mouse: the nearest box the mouse's ray enters.
    void Hover() {
        hovered_ = -1;
        if (object_ != nullptr || !(wireframe_ || gizmos_) || overlay_->WantsMouse() || shown_.empty()) {
            return;
        }
        double x = 0.0;
        double y = 0.0;
        glfwGetCursorPos(&window_, &x, &y);
        int windowWidth = 0;
        int windowHeight = 0;
        glfwGetWindowSize(&window_, &windowWidth, &windowHeight);
        if (windowWidth <= 0 || windowHeight <= 0) {
            return;
        }
        const glm::vec2 ndc{(2.0F * static_cast<float>(x) / static_cast<float>(windowWidth)) - 1.0F,
                            1.0F - (2.0F * static_cast<float>(y) / static_cast<float>(windowHeight))};
        const glm::mat4 inverse = glm::inverse(LotViewProjection());
        const auto unproject = [&](float depth) {
            const glm::vec4 point = inverse * glm::vec4{ndc, depth, 1.0F};
            return vec3(point) / point.w;
        };
        const vec3 from = unproject(-1.0F);
        hovered_ = NearestBox(boxes_, from, unproject(1.0F) - from);
    }

    // The camera's view and projection over the lot's meters.
    [[nodiscard]] glm::mat4 LotViewProjection() const {
        return camera_.MakeCamera(width_, height_).GetViewProjectionMatrix() * glm::scale(glm::mat4(1.0F), vec3(kS));
    }

    void DrawUi() {
        Hover();
        if (hovered_ >= 0) {
            const KitPiece& piece = shown_.at(static_cast<std::size_t>(hovered_));
            const vec3 size = piece.maximum - piece.minimum;
            ImGui::BeginTooltip();
            ImGui::Text("%s", kPieceNames.at(static_cast<std::size_t>(piece.kind)));
            if (piece.ornament != Ornament::None) {
                ImGui::Text("ornament: %s (facing %u)", OrnamentName(piece.ornament), static_cast<unsigned>(piece.facing));
            }
            ImGui::Text("floor %u", piece.floor);
            ImGui::Text("size %.2f x %.2f x %.2f m", static_cast<double>(size.x), static_cast<double>(size.y),
                        static_cast<double>(size.z));
            ImGui::Text("from %.2f, %.2f, %.2f", static_cast<double>(piece.minimum.x), static_cast<double>(piece.minimum.y),
                        static_cast<double>(piece.minimum.z));
            ImGui::EndTooltip();
        }
        if (const Object* clicked = ObjectListPanel(list_, object_, note_); clicked != nullptr) {
            Pick(*clicked);
        }
        if (object_ == nullptr) {
            Changed(BuildingStatePanel(building_, topFloor_, static_cast<int>(p_.floors), buildingSize_));
            (void)LevelPanel(state_.level, Levels());
        } else {
            const DrawBounds bounds = objects_->Bounds();
            bool changed = ObjectStatePanel(*object_, state_, bounds.maximum - bounds.minimum);
            changed |= LevelPanel(state_.level, Levels());
            if (object_->kind == ObjectKind::Outfit) {
                ImGui::Begin("Objects");
                changed |= objects_->Robot().Panel(state_.robot);
                ImGui::End();
            }
            bool back = false;
            if (from_ != nullptr) {
                ImGui::Begin("Objects");
                back = ImGui::Button("back to the robot");
                ImGui::End();
            }
            if (changed) {
                objects_->Show(*object_, state_);  // The camera stays.
            }
            MoveBetweenRobotAndItem(back);
            ImGui::SetNextWindowPos(ImVec2{10.0F, 10.0F}, ImGuiCond_FirstUseEver);
            ImGui::SetNextWindowSize(ImVec2{390.0F, 70.0F}, ImGuiCond_FirstUseEver);
            ImGui::Begin("Light");
            LightControls();
            ImGui::End();
            return;
        }
        ImGui::SetNextWindowPos(ImVec2{10.0F, 10.0F}, ImGuiCond_FirstUseEver);
        ImGui::SetNextWindowSize(ImVec2{390.0F, 880.0F}, ImGuiCond_FirstUseEver);
        ImGui::Begin("Building generator");
        ImGui::Text("%zu pieces", pieces_.size());
        const StyleRules& rules = RulesOf(p_.style);
        if (ImGui::CollapsingHeader("Building", ImGuiTreeNodeFlags_DefaultOpen)) {
            int style = static_cast<int>(p_.style);
            if (ImGui::BeginCombo("style", rules.name)) {
                for (int index = 0; index < kLabStyles; ++index) {
                    if (ImGui::Selectable(RulesOf(static_cast<LabStyle>(index)).name, index == style)) {
                        // A new style starts from its own lot, storey and facade.
                        const std::uint64_t seed = p_.seed;
                        p_ = DefaultsOf(static_cast<LabStyle>(index));
                        p_.seed = seed;
                        dirty_ = true;
                    }
                }
                ImGui::EndCombo();
            }
            if (ImGui::Button("style defaults")) {
                const std::uint64_t seed = p_.seed;
                p_ = DefaultsOf(p_.style);
                p_.seed = seed;
                dirty_ = true;
            }
            SliderInt("lot width (tiles)", &p_.lotWidth, rules.minWidth, rules.maxWidth);
            SliderInt("lot depth (tiles)", &p_.lotDepth, rules.minDepth, rules.maxDepth);
            int floors = static_cast<int>(p_.floors);
            if (SliderInt("floors", &floors, static_cast<int>(rules.minFloors), static_cast<int>(rules.maxFloors))) {
                p_.floors = static_cast<std::uint32_t>(floors);
            }
            int seed = static_cast<int>(p_.seed);
            if (Changed(ImGui::InputInt("seed", &seed))) {
                p_.seed = static_cast<std::uint64_t>(std::max(seed, 1));
            }
            ImGui::Checkbox("show the tile grid", &showGrid_);
        }
        Changed(MassingPanel(p_));
        if (ImGui::CollapsingHeader("Structure", ImGuiTreeNodeFlags_DefaultOpen)) {
            Changed(InteriorPanel(p_));
            Changed(ImGui::Checkbox("wireframe", &wireframe_));
            ImGui::SameLine();
            ImGui::Checkbox("block gizmos", &gizmos_);
            ImGui::TextDisabled("Each block's edges in its kind's colour; hover a block to name it.");
            if (wireframe_ || gizmos_) {
                for (int kind = 0; kind < kPieceKinds; ++kind) {
                    const vec3 color = KindLineColor(static_cast<PieceKind>(kind));
                    ImGui::TextColored(ImVec4{color.x, color.y, color.z, 1.0F}, "%s", kPieceNames.at(static_cast<std::size_t>(kind)));
                    if (kind % 5 != 4) {
                        ImGui::SameLine();
                    }
                }
            }
        }
        if (ImGui::CollapsingHeader("Neon and clutter", ImGuiTreeNodeFlags_DefaultOpen)) {
            Changed(ImGui::Checkbox("neon corners and roof lines", &p_.neon));
            Changed(ImGui::Checkbox("neon colour from the seed", &neonFromSeed_));
            Changed(ImGui::SliderFloat("clutter (AC units, pipes)", &p_.clutter, 0.0F, 1.0F));
            Changed(ImGui::Checkbox("blade signs over the street", &p_.bladeSigns));
            Changed(ImGui::Checkbox("billboards and dishes", &p_.billboards));
            Changed(ImGui::SliderFloat("billboard chance", &p_.billboardChance, 0.0F, 1.0F));
            Changed(ImGui::Checkbox("ornaments (Forma)", &p_.ornaments));
            Changed(ImGui::Checkbox("framed windows with sills (Forma)", &p_.windowFrames));
            Changed(ImGui::Checkbox("bevelled towers (Forma)", &p_.bevels));
        }
        Changed(DetailPanels(p_));
        if (ImGui::CollapsingHeader("Light")) {
            LightControls();
            Changed(ImGui::SliderFloat("lit windows", &litShare_, 0.0F, 1.0F));
        }
        if (ImGui::CollapsingHeader("Colours")) {
            for (std::size_t kind = 0; kind < colors_.size(); ++kind) {
                Changed(ImGui::ColorEdit3(kPieceNames.at(kind), &colors_.at(kind).x));
            }
        }
        ImGui::End();
    }

    void LightControls() {
        ImGui::SliderFloat("time of day", &hour_, 0.0F, 24.0F, "%.1f h");
    }

    void Regenerate() {
        dirty_ = false;
        p_ = Clamped(p_);
        pieces_ = GenerateBuilding(p_);
        topFloor_ = 0;
        for (const KitPiece& piece : pieces_) {
            topFloor_ = std::max(topFloor_, static_cast<int>(piece.floor) + 1);
        }
        building_.openFloor = std::clamp(building_.openFloor, 0, std::max(0, topFloor_ - 1));
        building_.siteFloors = std::clamp(building_.siteFloors, 0, static_cast<int>(p_.floors));
        LabBuild built = building_.stage == BuildingStage::Site
                             ? BuildLabSite(static_cast<std::uint32_t>(building_.siteFloors), p_, renderer_.Assets(), kS)
                             : BuildLabBuilding(p_, pieces_,
                                                {.cutaway = building_.stage == BuildingStage::Open,
                                                 .openFloor = building_.openFloor,
                                                 .wireframe = wireframe_,
                                                 .neonFromSeed = neonFromSeed_,
                                                 .litShare = litShare_,
                                                 .colors = colors_},
                                                models_, renderer_.Assets(), kS);
        shown_ = std::move(built.shown);
        batches_ = std::move(built.batches);
        if (HasLevels()) {
            levels_.Make(p_, pieces_,
                         {.neonFromSeed = neonFromSeed_, .litShare = litShare_, .colors = colors_},
                         models_, renderer_.Assets(), kS);
        } else {
            levels_.Clear();
        }
        signs_ = building_.stage == BuildingStage::Finished && !wireframe_
                     ? CivicSignBatches(p_, models_, renderer_.Assets(), kS)
                     : std::vector<MeshBatch>{};
        buildingSize_ = built.size;
        built_ = !batches_.empty() || wireframe_;  // Before the lot's grid joins them.
        gridBatches_ = showGrid_ ? LotGrid(p_, renderer_.Assets(), kS) : std::vector<MeshBatch>{};
        boxes_.clear();
        edges_.clear();
        for (const KitPiece& piece : shown_) {
            boxes_.push_back({piece.minimum, piece.maximum});
            AddBoxEdges(boxes_.back(), KindLineColor(piece.kind), edges_);
        }
    }

    void Render() {
        auto& assets = renderer_.Assets();
        queue_.Clear();
        // A rolling train turns its wheels.
        if (object_ != nullptr && object_->kind == ObjectKind::Train && state_.train.rolling) {
            state_.train.rolled += kRollMetersPerSecond * ImGui::GetIO().DeltaTime;
            objects_->Show(*object_, state_);
        }
        if (object_ == nullptr) {
            SubmitLot();
        } else {
            const std::chrono::duration<float> running = std::chrono::steady_clock::now() - started_;
            objects_->Submit(queue_, daylight_, camera_.MakeCamera(width_, height_), running.count());
        }
        SetLights();
        renderer_.Render(scene_, queue_, camera_.MakeCamera(width_, height_));
        if (object_ == nullptr) {
            DrawLines();
        }
    }

    void SubmitLot() {
        SubmitLotGround(queue_, p_, renderer_.Assets(), kS);
        MeasureBuilding();
        if (drawnLevel_ == 0) {
            for (const MeshBatch& batch : batches_) {
                queue_.SubmitOpaqueBatch(batch);
            }
        } else {
            levels_.Submit(queue_, drawnLevel_);
        }
        for (const MeshBatch& batch : signs_) {
            queue_.SubmitOpaqueBatch(batch);
        }
        for (const MeshBatch& batch : gridBatches_) {
            queue_.SubmitOpaqueBatch(batch);
        }
    }

    // The game's sun, sky and sky light at the hour, and a light from the
    // camera's side into what is open or alone on the ground.
    void SetLights() {
        auto& assets = renderer_.Assets();
        const double minute = static_cast<double>(hour_) * 60.0;
        daylight_ = CityView::DaylightAt(minute);
        renderer_.SetSky(CityView::SkyAt(minute, 0.0F));
        auto lights = scene_.GetDirectionalLights();
        LightBySky(lights[0], lights[1], minute, 0.0F);
        lights[2].SetDirection(-camera_.Offset());
        lights[2].SetColor(object_ != nullptr || building_.stage == BuildingStage::Open ? LinearColor(vec3{0.18F, 0.18F, 0.21F}) * (2.0F - daylight_)
                                                          : vec3(0.0F));
        const float glow = 1.0F - (0.75F * daylight_);
        assets.palette->SetGlow(glow);
        if (assets.windows != nullptr) {
            assets.windows->SetGlow(glow);
        }
        if (assets.facades != nullptr) {
            assets.facades->SetGlow(glow);
        }
    }

    void DrawLines() {
        if ((wireframe_ || gizmos_) && !edges_.empty()) {
            if (!lines_) {
                lines_ = std::make_unique<LabLines>();
            }
            const glm::mat4 viewProjection = LotViewProjection();
            // A wireframe shows every edge; gizmos hide the ones behind blocks.
            lines_->Draw(viewProjection, wireframe_ ? std::span<const LabBox>{} : std::span<const LabBox>{boxes_}, edges_);
            if (hovered_ >= 0) {
                std::vector<LabVertex> picked;
                AddBoxEdges(boxes_.at(static_cast<std::size_t>(hovered_)), vec3(1.0F), picked);
                lines_->Draw(viewProjection, {}, picked);
            }
        }
    }

    GLFWwindow& window_;
    std::chrono::steady_clock::time_point started_;
    int width_{kViewerWidth};
    int height_{kViewerHeight};
    GameRenderer renderer_;
    Scene scene_;
    RenderQueue queue_;
    OrbitCamera camera_;
    std::unique_ptr<ImGuiOverlay> overlay_;
    KitParams p_;
    std::vector<KitPiece> pieces_;
    std::vector<MeshBatch> batches_;
    std::vector<MeshBatch> gridBatches_;
    std::vector<MeshBatch> signs_;
    LabLevels levels_;
    std::optional<int> gameLevel_;  // Of the building, as the game keeps it.
    int drawnLevel_{};
    float meters_{};
    // The blocks drawn this frame (after the cutaway), their boxes and edges.
    std::vector<KitPiece> shown_;
    std::vector<LabBox> boxes_;
    std::vector<LabVertex> edges_;
    std::unique_ptr<LabLines> lines_;
    bool wireframe_{false};
    bool gizmos_{false};
    int hovered_{-1};
    std::array<vec3, kPieceKinds> colors_{};
    bool dirty_{true};
    BuildingState building_;
    glm::vec3 buildingSize_{0.0F};  // Of what stands, in meters.
    bool built_{false};             // Whether the building drew anything.
    bool showGrid_{true};
    bool neonFromSeed_{true};
    ModelCache models_{renderer_.Assets()};
    std::unique_ptr<ObjectView> objects_;
    const Object* object_{nullptr};  // The object shown; null: the building.
    const Object* from_{nullptr};    // The robot a part was opened from.
    OrbitCamera fromCamera_{vec3{0.0F}, 1.0F};  // And how it was looked at.
    int fromLevel_{kLevelAsInGame};
    ObjectState state_;
    ListState list_;
    std::string note_;
    int topFloor_{1};
    float hour_{13.0F};
    float daylight_{1.0F};  // From the hour, as the game has it.
    float litShare_{0.4F};
    bool dragging_{false};
    bool pressOnUi_{false};
    double lastX_{};
    double lastY_{};
};

}  // namespace

namespace mechapunk {

int RunViewer(GLFWwindow& window, const ViewerOptions& options, std::chrono::steady_clock::time_point started) {
    Lab lab(window, options, started);
    return options.pictures.empty() ? lab.Run() : lab.Pictures(options.pictures);
}

}  // namespace mechapunk
