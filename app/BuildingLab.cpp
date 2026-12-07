// The building lab: one building from the building kit (BuildingKit.hpp) on
// its lot of 1 m tiles, with every parameter of its generation in the UI, lit
// by day or night, and cut open at any floor. The game does not use the kit
// yet; this is where it is tried out.

#include <glad/gl.h>
// glad goes first
#include <GLFW/glfw3.h>
#include <spdlog/spdlog.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <exception>
#include <filesystem>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include <glm/ext/matrix_transform.hpp>
#include <glm/matrix.hpp>
#include <glm/ext/vector_float3.hpp>
#include <glm/trigonometric.hpp>

#include "BuildingKit.hpp"
#include "GameRenderer.hpp"
#include "LabLines.hpp"
#include "ImGuiOverlay.hpp"
#include "MeshBatch.hpp"
#include "OrbitCamera.hpp"
#include "RenderQueue.hpp"
#include "Scene.hpp"
#include "UiTheme.hpp"
#include "imgui.h"

namespace {

using namespace mechapunk;
using glm::vec3;

constexpr int kWindowWidth = 1600;
constexpr int kWindowHeight = 900;
// The game's scale: world units per meter.
constexpr float kS = 0.05F;
constexpr double kOrbitDegreesPerPixel = 0.25;

constexpr std::array kPieceNames{"slab",  "wall",  "glass",   "spandrel", "frame", "fin",   "louvre",
                                 "rail",  "parapet", "roof", "beacon",  "sign",  "neon",  "clutter", "panorama", "partition", "finish", "furniture"};
// Neon colours a building may take, picked by its seed.
constexpr std::array kNeon{glm::vec3{1.0F, 0.15F, 0.6F}, glm::vec3{0.1F, 0.9F, 1.0F}, glm::vec3{1.0F, 0.6F, 0.1F},
                           glm::vec3{0.6F, 0.25F, 1.0F}, glm::vec3{0.3F, 1.0F, 0.4F}};
constexpr float kCutHeight = 1.3F;  // Walls of the open floor are cut here.

// A bright colour for each kind of block's lines, round the colour wheel.
vec3 KindColor(PieceKind kind) {
    const float hue = static_cast<float>(kind) / static_cast<float>(kPieceKinds) * 6.0F;
    const auto channel = [&](float offset) {
        const float at = std::fmod(hue + offset, 6.0F);
        return std::clamp(std::abs(at - 3.0F) - 1.0F, 0.0F, 1.0F);
    };
    return vec3{channel(0.0F), channel(4.0F), channel(2.0F)} * 0.85F + vec3(0.15F);
}

class Lab {
public:
    explicit Lab(GLFWwindow& window)
        : window_(window), renderer_(kWindowWidth, kWindowHeight), camera_(vec3{0.0F, 0.6F, 0.0F}, 5.0F) {
        // Sun, sky fill, and a light from the camera's side for the cutaway.
        scene_.AddDirectionalLight(DirectionalLight(0.0F, -1.0F, 0.0F, 0.0F, 0.0F, 0.0F));
        scene_.AddDirectionalLight(DirectionalLight(0.3F, -1.0F, 0.5F, 0.0F, 0.0F, 0.0F));
        scene_.AddDirectionalLight(DirectionalLight(-0.4F, -0.6F, -0.3F, 0.0F, 0.0F, 0.0F));
        // Dark concrete and bronze: the city's art deco, under neon.
        // Brick walls, stone trim, dark steel window frames, bronze ornaments,
        // off-white air conditioners: the city's tenements, under neon.
        colors_ = {vec3{0.20F, 0.20F, 0.22F}, vec3{0.27F, 0.15F, 0.12F}, vec3{0.08F, 0.11F, 0.16F},
                   vec3{0.10F, 0.08F, 0.06F}, vec3{0.36F, 0.26F, 0.13F}, vec3{0.30F, 0.22F, 0.12F},
                   vec3{0.16F, 0.16F, 0.17F}, vec3{0.12F, 0.15F, 0.14F}, vec3{0.42F, 0.41F, 0.38F},
                   vec3{0.13F, 0.13F, 0.14F}, vec3{1.0F, 0.1F, 0.1F},   vec3{1.0F, 0.2F, 0.6F},
                   vec3{1.0F, 0.15F, 0.6F}, vec3{0.62F, 0.64F, 0.62F}, vec3{0.26F, 0.36F, 0.44F},
                   vec3{0.55F, 0.55F, 0.57F}, vec3{0.24F, 0.2F, 0.17F}, vec3{0.4F, 0.4F, 0.43F}};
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
        overlay_ = std::make_unique<ImGuiOverlay>(window_, ImGuiOverlaySettings{.iniFile = "mechapunk-buildings-ui.ini"});
        theme::Apply();
        Regenerate();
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
        while (glfwWindowShouldClose(&window_) == 0) {
            HandleMouse();
            if (width_ > 0 && height_ > 0) {
                overlay_->BeginFrame();
                DrawUi();
                if (dirty_) {
                    Regenerate();
                }
                Render();
                overlay_->Render();
                glfwSwapBuffers(&window_);
            }
            glfwPollEvents();
        }
        return EXIT_SUCCESS;
    }

private:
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
        if (!(wireframe_ || gizmos_) || overlay_->WantsMouse() || shown_.empty()) {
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
        const vec3 direction = unproject(1.0F) - from;
        float nearest = 2.0F;
        for (std::size_t index = 0; index < shown_.size(); ++index) {
            const KitPiece& piece = shown_[index];
            float enter = 0.0F;
            float leave = 1.0F;
            for (int axis = 0; axis < 3 && enter <= leave; ++axis) {
                if (std::abs(direction[axis]) < 1e-9F) {
                    if (from[axis] < piece.minimum[axis] || from[axis] > piece.maximum[axis]) {
                        leave = -1.0F;
                    }
                    continue;
                }
                float t0 = (piece.minimum[axis] - from[axis]) / direction[axis];
                float t1 = (piece.maximum[axis] - from[axis]) / direction[axis];
                if (t0 > t1) {
                    std::swap(t0, t1);
                }
                enter = std::max(enter, t0);
                leave = std::min(leave, t1);
            }
            if (enter <= leave && enter < nearest) {
                nearest = enter;
                hovered_ = static_cast<int>(index);
            }
        }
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
        if (ImGui::CollapsingHeader("Massing", ImGuiTreeNodeFlags_DefaultOpen)) {
            int podium = static_cast<int>(p_.podiumFloors);
            if (Changed(ImGui::SliderInt("podium floors", &podium, 1, 8))) {
                p_.podiumFloors = static_cast<std::uint32_t>(podium);
            }
            Changed(ImGui::SliderFloat("tower share of the lot", &p_.towerShare, 0.2F, 0.9F));
            int shape = static_cast<int>(p_.towerShape);
            if (Changed(ImGui::Combo("megatower shape", &shape, "from the seed\0level\0pyramid\0ramp\0spiral\0"))) {
                p_.towerShape = static_cast<TowerShape>(shape);
            }
            int window = static_cast<int>(p_.homeWindow);
            if (Changed(ImGui::Combo("cyberpunk homes' window", &window, "from the seed\0glass pods\0glass bands\0slits\0deep frames\0"))) {
                p_.homeWindow = static_cast<HomeWindow>(window);
            }
            int every = static_cast<int>(p_.setbackEvery);
            if (Changed(ImGui::SliderInt("setback every (floors)", &every, 1, 30))) {
                p_.setbackEvery = static_cast<std::uint32_t>(every);
            }
            Changed(ImGui::SliderInt("setback step (m)", &p_.setbackStep, 1, 8));
            Changed(ImGui::SliderInt("wing width (m)", &p_.wingWidth, 8, 30));
            int steps = static_cast<int>(p_.crownSteps);
            if (Changed(ImGui::SliderInt("ziggurat steps", &steps, 0, 4))) {
                p_.crownSteps = static_cast<std::uint32_t>(steps);
            }
            ImGui::TextDisabled("Each style uses the ones its recipe needs.");
        }
        if (ImGui::CollapsingHeader("Structure", ImGuiTreeNodeFlags_DefaultOpen)) {
            Changed(ImGui::Checkbox("interiors", &p_.interiors));
            ImGui::SameLine();
            Changed(ImGui::Checkbox("wireframe", &wireframe_));
            ImGui::SameLine();
            ImGui::Checkbox("block gizmos", &gizmos_);
            ImGui::TextDisabled("Each block's edges in its kind's colour; hover a block to name it.");
            if (wireframe_ || gizmos_) {
                for (int kind = 0; kind < kPieceKinds; ++kind) {
                    const vec3 color = KindColor(static_cast<PieceKind>(kind));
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
            Changed(ImGui::Checkbox("ornaments (Forma)", &p_.ornaments));
            Changed(ImGui::Checkbox("framed windows with sills (Forma)", &p_.windowFrames));
            Changed(ImGui::Checkbox("bevelled towers (Forma)", &p_.bevels));
        }
        if (ImGui::CollapsingHeader("Storey")) {
            Changed(ImGui::SliderFloat("floor height", &p_.floorHeight, 2.8F, 8.0F, "%.2f m"));
            Changed(ImGui::SliderFloat("slab thickness", &p_.slabThickness, 0.15F, 1.0F, "%.2f m"));
            Changed(ImGui::SliderFloat("slab edge out", &p_.slabProjection, 0.0F, 1.0F, "%.2f m"));
            Changed(ImGui::SliderFloat("wall thickness", &p_.wallThickness, 0.1F, 0.8F, "%.2f m"));
        }
        if (ImGui::CollapsingHeader("Facade")) {
            Changed(ImGui::Checkbox("facade from the style", &p_.kitFromStyle));
            if (!p_.kitFromStyle) {
                int kit = static_cast<int>(p_.kit);
                if (Changed(ImGui::Combo("facade", &kit,
                                         "punched windows\0ribbon windows\0curtain wall\0structural grid\0glass with fins\0blank walls\0art deco piers\0"))) {
                    p_.kit = static_cast<FacadeKit>(kit);
                }
            } else {
                ImGui::Text("facade: %s", FacadeKitName(rules.kit));
            }
            Changed(ImGui::SliderFloat("bay width", &p_.bayWidth, 1.5F, 8.0F, "%.2f m"));
            Changed(ImGui::SliderFloat("window width", &p_.windowWidth, 0.4F, 6.0F, "%.2f m"));
            Changed(ImGui::SliderFloat("sill", &p_.sill, 0.0F, 1.5F, "%.2f m"));
            Changed(ImGui::SliderFloat("head", &p_.head, 1.5F, 6.0F, "%.2f m"));
            Changed(ImGui::SliderFloat("pier width", &p_.pierWidth, 0.1F, 1.5F, "%.2f m"));
            Changed(ImGui::SliderFloat("pier depth (art deco)", &p_.pierDepth, 0.0F, 1.2F, "%.2f m"));
            Changed(ImGui::SliderFloat("glass recess", &p_.glassRecess, 0.0F, 0.7F, "%.2f m"));
            Changed(ImGui::SliderFloat("frame width", &p_.frameWidth, 0.02F, 0.3F, "%.2f m"));
            Changed(ImGui::SliderFloat("mullion spacing", &p_.mullionSpacing, 0.0F, 4.0F, "%.2f m"));
            Changed(ImGui::SliderFloat("fin depth", &p_.finDepth, 0.1F, 2.0F, "%.2f m"));
            Changed(ImGui::SliderFloat("fin width", &p_.finWidth, 0.05F, 0.6F, "%.2f m"));
            Changed(ImGui::SliderFloat("fin spacing", &p_.finSpacing, 0.6F, 5.0F, "%.2f m"));
            Changed(ImGui::SliderFloat("shopfront head", &p_.shopfrontHead, 2.0F, 5.5F, "%.2f m"));
        }
        if (ImGui::CollapsingHeader("Roof")) {
            Changed(ImGui::SliderFloat("parapet height", &p_.parapetHeight, 0.0F, 2.5F, "%.2f m"));
            Changed(ImGui::Checkbox("roof gear", &p_.roofGear));
            Changed(ImGui::SliderFloat("spire height", &p_.spireHeight, 0.0F, 80.0F, "%.0f m"));
        }
        if (ImGui::CollapsingHeader("Cutaway", ImGuiTreeNodeFlags_DefaultOpen)) {
            Changed(ImGui::Checkbox("open a floor", &cutaway_));
            if (cutaway_) {
                Changed(ImGui::SliderInt("open floor", &openFloor_, 0, std::max(0, topFloor_ - 1)));
                ImGui::TextWrapped("Floors above are hidden; the open floor's walls are cut at %.1f m.",
                                   static_cast<double>(kCutHeight));
            }
        }
        if (ImGui::CollapsingHeader("Light")) {
            ImGui::SliderFloat("daylight", &daylight_, 0.0F, 1.0F);
            ImGui::SliderFloat("sun height", &sunHeight_, 5.0F, 85.0F, "%.0f deg");
            ImGui::SliderFloat("sun bearing", &sunBearing_, 0.0F, 360.0F, "%.0f deg");
            Changed(ImGui::SliderFloat("lit windows", &litShare_, 0.0F, 1.0F));
        }
        if (ImGui::CollapsingHeader("Colours")) {
            for (std::size_t kind = 0; kind < colors_.size(); ++kind) {
                Changed(ImGui::ColorEdit3(kPieceNames.at(kind), &colors_.at(kind).x));
            }
        }
        ImGui::End();
    }

    void Regenerate() {
        dirty_ = false;
        p_ = Clamped(p_);
        pieces_ = GenerateBuilding(p_);
        topFloor_ = 0;
        for (const KitPiece& piece : pieces_) {
            topFloor_ = std::max(topFloor_, static_cast<int>(piece.floor) + 1);
        }
        openFloor_ = std::clamp(openFloor_, 0, std::max(0, topFloor_ - 1));
        auto& palette = *renderer_.Assets().palette;
        const vec3 windowLight{0.55F, 0.42F, 0.25F};
        if (!ornamentsLoaded_) {
            LoadOrnaments();
        }
        struct Group {
            const Mesh* mesh{};
            std::shared_ptr<const Material> material;
            std::vector<Transform> transforms;
        };
        std::map<std::pair<const Mesh*, const Material*>, Group> groups;
        const auto open = static_cast<std::uint32_t>(openFloor_);
        const float cut = (static_cast<float>(open) * p_.floorHeight) + p_.slabThickness + kCutHeight;
        shown_.clear();
        for (KitPiece piece : pieces_) {
            const auto ornament = static_cast<std::size_t>(piece.ornament);
            const Mesh* mesh = ornament != 0 ? ornamentMeshes_.at(ornament).get() : nullptr;
            if (cutaway_ && piece.floor >= open && mesh != nullptr) {
                continue;  // An ornament cannot be cut; it goes with its floor.
            }
            if (cutaway_ && piece.floor >= open) {
                // The open floor is cut at sill height; everything above it goes.
                if (piece.floor > open || piece.minimum.y >= cut) {
                    continue;
                }
                piece.maximum.y = std::min(piece.maximum.y, cut);
            }
            shown_.push_back(piece);
            if (wireframe_) {
                continue;  // Only the lines are drawn.
            }
            vec3 color = colors_.at(static_cast<std::size_t>(piece.kind));
            if (piece.kind == PieceKind::Furniture) {
                // Furniture in a few dark finishes, one a piece.
                constexpr std::array kFinishes{vec3{1.0F}, vec3{1.6F, 0.7F, 0.7F}, vec3{0.6F, 1.1F, 1.2F},
                                               vec3{1.4F, 1.2F, 0.8F}, vec3{0.75F}};
                color *= kFinishes.at(piece.index % kFinishes.size());
            }
            std::shared_ptr<const Material> material = palette.Get(color);
            if (piece.kind == PieceKind::Neon) {
                const vec3 neon = neonFromSeed_ ? kNeon.at(p_.seed % kNeon.size()) : color;
                material = palette.GetGlowing(neon, neon * 3.0F);
            } else if (piece.kind == PieceKind::Beacon || piece.kind == PieceKind::Sign) {
                material = palette.GetGlowing(color, color * 3.0F);
            } else if (piece.kind == PieceKind::Glass || piece.kind == PieceKind::Panorama) {
                std::uint32_t hash = (piece.index * 2654435761U) ^ (piece.floor * 83492791U) ^
                                     static_cast<std::uint32_t>(p_.seed * 73856093U);
                hash ^= hash >> 15U;
                hash *= 2246822519U;
                hash ^= hash >> 13U;
                if (static_cast<float>(hash % 1000U) < litShare_ * 1000.0F) {
                    material = palette.GetGlowing(color, windowLight);
                }
            }
            const Mesh* drawn = mesh != nullptr ? mesh : renderer_.Assets().cube.get();
            auto& group = groups[{drawn, material.get()}];
            group.mesh = drawn;
            group.material = material;
            if (const Mesh* accent = accentMeshes_.at(ornament).get(); mesh != nullptr && accent != nullptr) {
                const vec3 neon = kNeon.at(p_.seed % kNeon.size());
                const auto glowing = palette.GetGlowing(neon, neon * 2.0F);
                auto& lit = groups[{accent, glowing.get()}];
                lit.mesh = accent;
                lit.material = glowing;
                lit.transforms.push_back(FitOrnament(*mesh, piece));
            }
            group.transforms.push_back(mesh != nullptr ? FitOrnament(*mesh, piece)
                                                       : Transform{.position = vec3{(piece.minimum.x + piece.maximum.x) * 0.5F,
                                                                                    piece.minimum.y,
                                                                                    (piece.minimum.z + piece.maximum.z) * 0.5F} * kS,
                                                                   .rotationDegrees = vec3(0.0F),
                                                                   .scale = (piece.maximum - piece.minimum) * kS});
        }
        // The tile grid round the lot (a line every meter, a stronger one
        // every five), and the lot's edge in a bright line.
        const auto w = static_cast<float>(p_.lotWidth);
        const auto d = static_cast<float>(p_.lotDepth);
        const auto line = [&](vec3 centre, vec3 size, vec3 color) {
            const auto material = palette.GetGlowing(color, color * 0.6F);
            const Mesh* cube = renderer_.Assets().cube.get();
            auto& group = groups[{cube, material.get()}];
            group.mesh = cube;
            group.material = material;
            group.transforms.push_back({.position = centre * kS, .rotationDegrees = vec3(0.0F), .scale = size * kS});
        };
        if (showGrid_) {
            constexpr int kMargin = 20;
            const float x0 = -(w * 0.5F) - kMargin;
            const float z0 = -(d * 0.5F) - kMargin;
            const float spanX = w + (2.0F * kMargin);
            const float spanZ = d + (2.0F * kMargin);
            for (int index = 0; index <= p_.lotWidth + (2 * kMargin); ++index) {
                const bool major = (index - kMargin) % 5 == 0;
                line({x0 + static_cast<float>(index), 0.03F, z0 + (spanZ * 0.5F)},
                     {major ? 0.35F : 0.15F, 0.03F, spanZ},
                     major ? vec3{0.2F, 0.32F, 0.36F} : vec3{0.09F, 0.12F, 0.14F});
            }
            for (int index = 0; index <= p_.lotDepth + (2 * kMargin); ++index) {
                const bool major = (index - kMargin) % 5 == 0;
                line({x0 + (spanX * 0.5F), 0.03F, z0 + static_cast<float>(index)},
                     {spanX, 0.03F, major ? 0.35F : 0.15F},
                     major ? vec3{0.2F, 0.32F, 0.36F} : vec3{0.09F, 0.12F, 0.14F});
            }
            const vec3 edge{0.1F, 0.9F, 1.0F};
            line({0.0F, 0.05F, -(d * 0.5F)}, {w + 0.4F, 0.05F, 0.4F}, edge);
            line({0.0F, 0.05F, d * 0.5F}, {w + 0.4F, 0.05F, 0.4F}, edge);
            line({-(w * 0.5F), 0.05F, 0.0F}, {0.4F, 0.05F, d + 0.4F}, edge);
            line({w * 0.5F, 0.05F, 0.0F}, {0.4F, 0.05F, d + 0.4F}, edge);
        }
        boxes_.clear();
        edges_.clear();
        for (const KitPiece& piece : shown_) {
            boxes_.push_back({piece.minimum, piece.maximum});
            AddBoxEdges(boxes_.back(), KindColor(piece.kind), edges_);
        }
        batches_.clear();
        for (auto& [key, group] : groups) {
            batches_.emplace_back(*group.mesh, gsl_lite::not_null{group.material}, group.transforms);
        }
    }

    // The ornaments modelled in Forma; one that will not load is drawn as
    // its box.
    void LoadOrnaments() {
        ornamentsLoaded_ = true;
        for (int index = 1; index < kOrnaments; ++index) {
            const std::string path =
                std::string("models/deco/") + OrnamentName(static_cast<Ornament>(index)) + ".obj";
            try {
                ornamentMeshes_.at(static_cast<std::size_t>(index)) =
                    std::make_unique<Mesh>(gsl_lite::not_null{renderer_.Assets().ground}, path);
            } catch (const std::exception& error) {
                spdlog::warn("ornament {} not loaded: {}", path, error.what());
            }
            // Lit parts, drawn glowing in the building's neon colour.
            const std::string accent =
                std::string("models/deco/") + OrnamentName(static_cast<Ornament>(index)) + "_accent.obj";
            if (std::filesystem::exists(accent)) {
                try {
                    accentMeshes_.at(static_cast<std::size_t>(index)) =
                        std::make_unique<Mesh>(gsl_lite::not_null{renderer_.Assets().ground}, accent);
                } catch (const std::exception& error) {
                    spdlog::warn("ornament {} not loaded: {}", accent, error.what());
                }
            }
        }
    }

    // The mesh fitted into the piece's box, its front turned out of the wall.
    static Transform FitOrnament(const Mesh& mesh, const KitPiece& piece) {
        const Bounds& bounds = mesh.GetBounds();
        const vec3 size = glm::max(bounds.max - bounds.min, vec3(1e-4F));
        const vec3 box = piece.maximum - piece.minimum;
        const bool turned = piece.facing % 2U == 1U;
        const vec3 scale{(turned ? box.z : box.x) / size.x, box.y / size.y, (turned ? box.x : box.z) / size.z};
        const float angle = 90.0F * static_cast<float>(piece.facing);
        const vec3 local{(bounds.min.x + bounds.max.x) * 0.5F * scale.x, bounds.min.y * scale.y,
                         (bounds.min.z + bounds.max.z) * 0.5F * scale.z};
        const float cosine = std::cos(glm::radians(angle));
        const float sine = std::sin(glm::radians(angle));
        const vec3 moved{(local.x * cosine) + (local.z * sine), local.y, (-local.x * sine) + (local.z * cosine)};
        const vec3 bottom{(piece.minimum.x + piece.maximum.x) * 0.5F, piece.minimum.y,
                          (piece.minimum.z + piece.maximum.z) * 0.5F};
        return {.position = (bottom - moved) * kS, .rotationDegrees = vec3{0.0F, angle, 0.0F}, .scale = scale * kS};
    }

    void Render() {
        auto& assets = renderer_.Assets();
        queue_.Clear();
        // The ground, and a street along the front.
        queue_.SubmitOpaqueMesh(*assets.cube,
                                Transform{.position = {0.0F, -0.02F, 0.0F}, .rotationDegrees = vec3(0.0F),
                                          .scale = {12.0F, 0.02F, 12.0F}},
                                assets.palette->Get(vec3{0.09F, 0.09F, 0.1F}));
        // The street along the lot's front: a 3 m pavement and the road.
        const float front = static_cast<float>(p_.lotDepth) * 0.5F;
        queue_.SubmitOpaqueMesh(*assets.cube,
                                Transform{.position = {0.0F, -0.005F, (front + 1.5F) * kS}, .rotationDegrees = vec3(0.0F),
                                          .scale = {12.0F, 0.012F, 3.0F * kS}},
                                assets.palette->Get(vec3{0.14F, 0.14F, 0.15F}));
        queue_.SubmitOpaqueMesh(*assets.cube,
                                Transform{.position = {0.0F, -0.005F, (front + 9.0F) * kS}, .rotationDegrees = vec3(0.0F),
                                          .scale = {12.0F, 0.006F, 12.0F * kS}},
                                assets.palette->Get(vec3{0.05F, 0.05F, 0.06F}));
        for (const MeshBatch& batch : batches_) {
            queue_.SubmitOpaqueBatch(batch);
        }
        // Light: the sun from its bearing and height, the sky's fill, and a
        // light into the cutaway.
        const float height = glm::radians(sunHeight_);
        const float bearing = glm::radians(sunBearing_);
        const vec3 toSun{std::cos(height) * std::sin(bearing), std::sin(height), std::cos(height) * std::cos(bearing)};
        auto lights = scene_.GetDirectionalLights();
        lights[0].SetDirection(-toSun);
        lights[0].SetColor(vec3{1.0F, 0.95F, 0.85F} * 2.2F * daylight_);
        lights[1].SetColor(glm::mix(vec3{0.03F, 0.035F, 0.06F}, vec3{0.35F, 0.4F, 0.5F}, daylight_));
        lights[2].SetColor(cutaway_ ? vec3{0.5F, 0.48F, 0.45F} : vec3(0.0F));
        assets.palette->SetGlow(1.0F - (0.75F * daylight_));
        renderer_.Render(scene_, queue_, camera_.MakeCamera(width_, height_));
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
    int width_{kWindowWidth};
    int height_{kWindowHeight};
    GameRenderer renderer_;
    Scene scene_;
    RenderQueue queue_;
    OrbitCamera camera_;
    std::unique_ptr<ImGuiOverlay> overlay_;
    KitParams p_;
    std::vector<KitPiece> pieces_;
    std::vector<MeshBatch> batches_;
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
    bool cutaway_{false};
    int openFloor_{0};
    bool showGrid_{true};
    bool neonFromSeed_{true};
    bool ornamentsLoaded_{false};
    std::array<std::unique_ptr<Mesh>, kOrnaments> ornamentMeshes_{};
    std::array<std::unique_ptr<Mesh>, kOrnaments> accentMeshes_{};
    int topFloor_{1};
    float daylight_{1.0F};
    float sunHeight_{40.0F};
    float sunBearing_{140.0F};
    float litShare_{0.4F};
    bool dragging_{false};
    bool pressOnUi_{false};
    double lastX_{};
    double lastY_{};
};

}  // namespace

int main() {
    if (glfwInit() == 0) {
        return EXIT_FAILURE;
    }
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 6);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    GLFWwindow* window = glfwCreateWindow(kWindowWidth, kWindowHeight, "Mechapunk building lab", nullptr, nullptr);
    if (window == nullptr) {
        glfwTerminate();
        return EXIT_FAILURE;
    }
    glfwMakeContextCurrent(window);
    glfwSwapInterval(1);
    if (gladLoadGL(static_cast<GLADloadfunc>(glfwGetProcAddress)) == 0 || !GLAD_GL_VERSION_4_6) {
        spdlog::critical("OpenGL 4.6 core is required");
        glfwDestroyWindow(window);
        glfwTerminate();
        return EXIT_FAILURE;
    }
    glEnable(GL_CULL_FACE);
    glCullFace(GL_BACK);
    glFrontFace(GL_CCW);
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LESS);
    glClearColor(0.0F, 0.0F, 0.0F, 1.0F);
    int result = EXIT_FAILURE;
    try {
        Lab lab(*window);
        result = lab.Run();
    } catch (const std::exception& error) {
        spdlog::critical("The building lab failed: {}", error.what());
    }
    glfwDestroyWindow(window);
    glfwTerminate();
    return result;
}
