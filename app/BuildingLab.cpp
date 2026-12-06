// The building lab: one building from the building kit (BuildingKit.hpp) with
// every parameter of its generation in the UI, lit by day or night, and cut
// open at any floor to show that floor's plan. The game does not use the kit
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
#include <map>
#include <memory>
#include <string>
#include <vector>

#include <glm/ext/matrix_transform.hpp>
#include <glm/ext/vector_float3.hpp>
#include <glm/trigonometric.hpp>

#include "BuildingKit.hpp"
#include "GameRenderer.hpp"
#include "ImGuiOverlay.hpp"
#include "Interior.hpp"
#include "MeshBatch.hpp"
#include "OrbitCamera.hpp"
#include "Props.hpp"
#include "RenderQueue.hpp"
#include "Scene.hpp"
#include "UiTheme.hpp"
#include "imgui.h"
#include "mechapunk/sim/BuildingForm.hpp"

namespace {

using namespace mechapunk;
using glm::vec3;

constexpr int kWindowWidth = 1600;
constexpr int kWindowHeight = 900;
// The game's scale: world units per meter.
constexpr float kS = 0.05F;
constexpr float kGlassOpacity = 0.3F;
constexpr double kOrbitDegreesPerPixel = 0.25;

constexpr std::array kStyles{
    sim::BuildingStyle::Slab,       sim::BuildingStyle::Setback,    sim::BuildingStyle::Terraced,
    sim::BuildingStyle::Gallery,    sim::BuildingStyle::Stacked,    sim::BuildingStyle::Staggered,
    sim::BuildingStyle::PointTower, sim::BuildingStyle::Skyscraper, sim::BuildingStyle::TwinTowers,
    sim::BuildingStyle::Shed};
constexpr std::array kStyleNames{"slab",     "setback",     "terraced",   "deck access",
                                 "stacked",  "staggered",   "point tower", "skyscraper",
                                 "twin towers", "shed"};
constexpr std::array kPieceNames{"slab",  "wall",    "glass",   "spandrel", "frame", "fin",
                                 "louvre", "rail",   "parapet", "roof",     "beacon"};
constexpr std::array kTrades{"Smelting", "Assembly", "Service", "Kitchen", "Server", "Office"};
constexpr std::array kStores{sim::RoomKind::Bar,        sim::RoomKind::Diner,  sim::RoomKind::Shop,
                             sim::RoomKind::ChargingBay, sim::RoomKind::Arcade, sim::RoomKind::Clinic};

// A building of the lab's style filled the way the simulation fills one, so
// the game's floor plans can be shown in the cutaway.
sim::Building Filled(const KitParams& params) {
    sim::Building building;
    building.id = sim::EntityId{params.id};
    building.kind = params.kind;
    building.style = params.style;
    building.floors = params.floors;
    std::uint64_t next = 1000;
    const auto add = [&](std::uint32_t floor, sim::RoomKind kind, std::string name, sim::ApartmentClass apartment) {
        building.rooms.push_back({.id = sim::EntityId{next++}, .name = std::move(name), .kind = kind,
                                  .floor = floor, .capacity = 4, .apartmentClass = apartment});
    };
    for (std::uint32_t floor = 0; floor < params.floors; ++floor) {
        const sim::FloorPlate plate = sim::PlateOf(building, floor);
        if (params.kind == sim::BuildingKind::Workplace) {
            for (std::uint32_t index = 0; index < sim::WorkspacesOn(plate); ++index) {
                add(floor, sim::RoomKind::Workspace,
                    std::string(kTrades.at((floor + index) % kTrades.size())) + " floor", sim::ApartmentClass::None);
            }
        } else if (floor == 0) {
            for (std::uint32_t index = 0; index < sim::StoresOn(plate); ++index) {
                add(floor, kStores.at(index % kStores.size()), "Store", sim::ApartmentClass::None);
            }
        } else {
            const auto wanted = static_cast<sim::ApartmentClass>(1 + ((floor + params.id) % 4));
            const sim::ApartmentClass fit = sim::FitClass(plate, wanted);
            for (std::uint32_t index = 0; index < sim::HomesOn(plate, fit); ++index) {
                add(floor, sim::RoomKind::Apartment, "Home", fit);
            }
        }
    }
    return building;
}

class Lab {
public:
    explicit Lab(GLFWwindow& window)
        : window_(window), renderer_(kWindowWidth, kWindowHeight), camera_(vec3{0.0F, 0.6F, 0.0F}, 4.0F) {
        // Sun, sky fill, and a light from the camera's side for the cutaway.
        scene_.AddDirectionalLight(DirectionalLight(0.0F, -1.0F, 0.0F, 0.0F, 0.0F, 0.0F));
        scene_.AddDirectionalLight(DirectionalLight(0.3F, -1.0F, 0.5F, 0.0F, 0.0F, 0.0F));
        scene_.AddDirectionalLight(DirectionalLight(-0.4F, -0.6F, -0.3F, 0.0F, 0.0F, 0.0F));
        colors_ = {vec3{0.36F, 0.37F, 0.40F}, vec3{0.30F, 0.31F, 0.34F}, vec3{0.10F, 0.13F, 0.18F},
                   vec3{0.06F, 0.07F, 0.09F}, vec3{0.12F, 0.12F, 0.13F}, vec3{0.15F, 0.16F, 0.18F},
                   vec3{0.20F, 0.21F, 0.23F}, vec3{0.18F, 0.18F, 0.19F}, vec3{0.33F, 0.34F, 0.37F},
                   vec3{0.24F, 0.25F, 0.27F}, vec3{1.0F, 0.1F, 0.1F}};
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

    void DrawUi() {
        ImGui::SetNextWindowPos(ImVec2{10.0F, 10.0F}, ImGuiCond_FirstUseEver);
        ImGui::SetNextWindowSize(ImVec2{380.0F, 860.0F}, ImGuiCond_FirstUseEver);
        ImGui::Begin("Building generator");
        ImGui::Text("%zu pieces", pieces_.size());
        if (ImGui::CollapsingHeader("Building", ImGuiTreeNodeFlags_DefaultOpen)) {
            int style = 0;
            for (std::size_t index = 0; index < kStyles.size(); ++index) {
                style = kStyles[index] == p_.style ? static_cast<int>(index) : style;
            }
            if (Changed(ImGui::Combo("style", &style, kStyleNames.data(), static_cast<int>(kStyleNames.size())))) {
                p_.style = kStyles.at(static_cast<std::size_t>(style));
            }
            int kind = p_.kind == sim::BuildingKind::Habitat ? 0 : 1;
            if (Changed(ImGui::Combo("kind", &kind, "habitat\0workplace\0"))) {
                p_.kind = kind == 0 ? sim::BuildingKind::Habitat : sim::BuildingKind::Workplace;
            }
            int floors = static_cast<int>(p_.floors);
            if (Changed(ImGui::SliderInt("floors", &floors, 1, 60))) {
                p_.floors = static_cast<std::uint32_t>(floors);
            }
            int id = static_cast<int>(p_.id);
            if (Changed(ImGui::InputInt("seed (id)", &id))) {
                p_.id = static_cast<std::uint64_t>(std::max(id, 1));
            }
            Changed(ImGui::Checkbox("own plate above the ground floor", &p_.customPlate));
            if (p_.customPlate) {
                int core = p_.core == sim::CorePlace::West ? 0 : 1;
                if (Changed(ImGui::Combo("core", &core, "west end\0middle\0"))) {
                    p_.core = core == 0 ? sim::CorePlace::West : sim::CorePlace::Middle;
                }
                const int most = p_.core == sim::CorePlace::West ? 6 : 3;
                const std::array names{"east front bays", "east back bays", "west front bays", "west back bays"};
                for (std::size_t side = 0; side < (p_.core == sim::CorePlace::West ? 2U : 4U); ++side) {
                    int bays = p_.bays[side];
                    if (Changed(ImGui::SliderInt(names.at(side), &bays, 0, most))) {
                        p_.bays[side] = static_cast<std::uint8_t>(bays);
                    }
                }
                Changed(ImGui::Checkbox("slim core", &p_.slimCore));
            }
        }
        if (ImGui::CollapsingHeader("Storey", ImGuiTreeNodeFlags_DefaultOpen)) {
            Changed(ImGui::SliderFloat("floor height", &p_.floorHeight, 2.8F, 6.0F, "%.2f m"));
            Changed(ImGui::SliderFloat("slab thickness", &p_.slabThickness, 0.15F, 1.0F, "%.2f m"));
            Changed(ImGui::SliderFloat("slab edge out", &p_.slabProjection, 0.0F, 1.0F, "%.2f m"));
            Changed(ImGui::SliderFloat("wall thickness", &p_.wallThickness, 0.1F, 0.8F, "%.2f m"));
        }
        if (ImGui::CollapsingHeader("Facade", ImGuiTreeNodeFlags_DefaultOpen)) {
            Changed(ImGui::Checkbox("facade from the style", &p_.kitFromStyle));
            if (!p_.kitFromStyle) {
                int kit = static_cast<int>(p_.kit);
                if (Changed(ImGui::Combo("facade", &kit,
                                         "punched windows\0ribbon windows\0curtain wall\0structural grid\0glass with fins\0"))) {
                    p_.kit = static_cast<FacadeKit>(kit);
                }
            } else {
                ImGui::Text("facade: %s", FacadeKitName(KitOfStyle(p_.style)));
            }
            Changed(ImGui::SliderFloat("window width", &p_.windowWidth, 0.5F, 3.3F, "%.2f m"));
            Changed(ImGui::SliderFloat("sill", &p_.sill, 0.0F, 1.5F, "%.2f m"));
            Changed(ImGui::SliderFloat("head", &p_.head, 1.5F, 5.5F, "%.2f m"));
            Changed(ImGui::SliderFloat("pier width", &p_.pierWidth, 0.1F, 1.5F, "%.2f m"));
            Changed(ImGui::SliderFloat("glass recess", &p_.glassRecess, 0.0F, 0.7F, "%.2f m"));
            Changed(ImGui::SliderFloat("frame width", &p_.frameWidth, 0.02F, 0.3F, "%.2f m"));
            Changed(ImGui::SliderFloat("mullion spacing", &p_.mullionSpacing, 0.0F, 4.0F, "%.2f m"));
            Changed(ImGui::SliderFloat("fin depth", &p_.finDepth, 0.1F, 2.0F, "%.2f m"));
            Changed(ImGui::SliderFloat("fin width", &p_.finWidth, 0.05F, 0.6F, "%.2f m"));
            Changed(ImGui::SliderFloat("fin spacing", &p_.finSpacing, 0.6F, 5.0F, "%.2f m"));
            Changed(ImGui::SliderFloat("shopfront head", &p_.shopfrontHead, 2.0F, 5.5F, "%.2f m"));
            Changed(ImGui::SliderFloat("core slit width", &p_.slitWidth, 0.2F, 1.5F, "%.2f m"));
            Changed(ImGui::SliderFloat("louvre spacing", &p_.louvreSpacing, 0.1F, 1.0F, "%.2f m"));
        }
        if (ImGui::CollapsingHeader("Roof", ImGuiTreeNodeFlags_DefaultOpen)) {
            Changed(ImGui::SliderFloat("parapet height", &p_.parapetHeight, 0.0F, 2.5F, "%.2f m"));
            Changed(ImGui::Checkbox("roof gear", &p_.roofGear));
            Changed(ImGui::SliderFloat("crown height", &p_.crownHeight, 0.0F, 12.0F, "%.1f m"));
            Changed(ImGui::SliderFloat("spire height", &p_.spireHeight, 0.0F, 80.0F, "%.0f m"));
        }
        if (ImGui::CollapsingHeader("Cutaway", ImGuiTreeNodeFlags_DefaultOpen)) {
            Changed(ImGui::Checkbox("open a floor", &cutaway_));
            if (cutaway_) {
                Changed(ImGui::SliderInt("open floor", &openFloor_, 0, static_cast<int>(p_.floors) - 1));
                ImGui::Checkbox("the game's floor plan", &showPlan_);
                if (p_.customPlate) {
                    ImGui::TextWrapped("The game's plan follows the style's plates, not the own plate.");
                }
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
        p_.floors = std::max(p_.floors, 1U);
        openFloor_ = std::clamp(openFloor_, 0, static_cast<int>(p_.floors) - 1);
        pieces_ = GenerateBuilding(p_);
        auto& palette = *renderer_.Assets().palette;
        const vec3 windowLight{0.55F, 0.42F, 0.25F};
        std::map<const Material*, std::pair<std::shared_ptr<const Material>, std::vector<Transform>>> groups;
        const auto open = static_cast<std::uint32_t>(openFloor_);
        for (const KitPiece& piece : pieces_) {
            if (cutaway_) {
                const float slabTop = (static_cast<float>(piece.floor) * p_.floorHeight) + p_.slabThickness;
                const bool floorSlab = piece.kind == PieceKind::Slab && piece.maximum.y <= slabTop + 0.01F;
                if (piece.floor > open || (piece.floor == open && !floorSlab)) {
                    continue;
                }
            }
            const vec3 color = colors_.at(static_cast<std::size_t>(piece.kind));
            std::shared_ptr<const Material> material = palette.Get(color);
            if (piece.kind == PieceKind::Beacon) {
                material = palette.GetGlowing(color, color * 3.0F);
            } else if (piece.kind == PieceKind::Glass) {
                std::uint32_t hash = (piece.index * 2654435761U) ^ (piece.floor * 83492791U) ^
                                     static_cast<std::uint32_t>(p_.id * 73856093U);
                hash ^= hash >> 15U;
                hash *= 2246822519U;
                hash ^= hash >> 13U;
                if (static_cast<float>(hash % 1000U) < litShare_ * 1000.0F) {
                    material = palette.GetGlowing(color, windowLight);
                }
            }
            auto& group = groups[material.get()];
            group.first = material;
            group.second.push_back({.position = vec3{(piece.minimum.x + piece.maximum.x) * 0.5F, piece.minimum.y,
                                                     (piece.minimum.z + piece.maximum.z) * 0.5F} * kS,
                                    .rotationDegrees = vec3(0.0F),
                                    .scale = (piece.maximum - piece.minimum) * kS});
        }
        batches_.clear();
        for (auto& [key, group] : groups) {
            batches_.emplace_back(*renderer_.Assets().cube, gsl_lite::not_null{group.first}, group.second);
        }
        plan_.reset();
        if (cutaway_) {
            plan_ = std::make_unique<FloorPlan>(PlanFloor(Filled(p_), open));
        }
    }

    void SubmitPlan() {
        if (!plan_ || !showPlan_) {
            return;
        }
        auto& assets = renderer_.Assets();
        const float y = (static_cast<float>(openFloor_) * p_.floorHeight) + p_.slabThickness;
        const vec3 origin{0.0F, y, 0.0F};
        for (const WallBox& box : plan_->boxes) {
            const vec3 minimum = (box.minimum + origin) * kS;
            const vec3 maximum = (box.maximum + origin) * kS;
            const Transform transform{.position = {(minimum.x + maximum.x) * 0.5F, minimum.y, (minimum.z + maximum.z) * 0.5F},
                                      .rotationDegrees = vec3(0.0F),
                                      .scale = maximum - minimum};
            const auto material = assets.palette->Get(box.color);
            if (box.glass) {
                queue_.SubmitTransparentMesh(*assets.cube, transform, material, kGlassOpacity);
            } else {
                queue_.SubmitOpaqueMesh(*assets.cube, transform, material);
            }
        }
        for (const PlacedProp& prop : plan_->props) {
            const vec3 at = (prop.position + origin) * kS;
            const glm::mat4 base = glm::rotate(glm::translate(glm::mat4(1.0F), at), glm::radians(prop.yawDegrees),
                                               vec3{0.0F, 1.0F, 0.0F});
            for (const PropPart& part : Prop(prop.kind)) {
                const glm::mat4 joint = glm::rotate(glm::translate(base, part.pivot * kS), glm::radians(part.angleX),
                                                    vec3{1.0F, 0.0F, 0.0F});
                const Transform transform{.position = vec3(joint * glm::vec4(part.base * kS, 1.0F)),
                                          .rotationDegrees = {part.angleX, prop.yawDegrees, 0.0F},
                                          .scale = part.size * kS};
                const vec3 color = part.tinted ? prop.tint : part.color;
                const auto material = part.glows ? assets.palette->GetGlowing(color, color * 3.0F)
                                                 : assets.palette->Get(color);
                if (part.glass) {
                    queue_.SubmitTransparentMesh(*assets.cube, transform, material, kGlassOpacity);
                } else {
                    queue_.SubmitOpaqueMesh(*assets.cube, transform, material);
                }
            }
        }
    }

    void Render() {
        auto& assets = renderer_.Assets();
        queue_.Clear();
        // The ground, and a street along the front.
        queue_.SubmitOpaqueMesh(*assets.cube,
                                Transform{.position = {0.0F, -0.02F, 0.0F}, .rotationDegrees = vec3(0.0F),
                                          .scale = {12.0F, 0.02F, 12.0F}},
                                assets.palette->Get(vec3{0.09F, 0.09F, 0.1F}));
        queue_.SubmitOpaqueMesh(*assets.cube,
                                Transform{.position = {0.0F, -0.005F, 15.0F * kS}, .rotationDegrees = vec3(0.0F),
                                          .scale = {12.0F, 0.006F, 6.0F * kS}},
                                assets.palette->Get(vec3{0.05F, 0.05F, 0.06F}));
        for (const MeshBatch& batch : batches_) {
            queue_.SubmitOpaqueBatch(batch);
        }
        SubmitPlan();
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
    std::unique_ptr<FloorPlan> plan_;
    std::array<vec3, kPieceKinds> colors_{};
    bool dirty_{true};
    bool cutaway_{false};
    int openFloor_{0};
    bool showPlan_{true};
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
