// The main menu (task AJ3): the splash art filling the window - cut where
// the ratios differ - with the buttons over it, Continue, New Game - asking
// first when a save exists - Quit, and the version in the corner. The loop
// mirrors the loading screen's: one opaque full-screen ImGui window, drawn,
// swapped, polled.

#include <glad/gl.h>
// glad goes first
#include <GLFW/glfw3.h>

#include <algorithm>
#include <cstdint>
#include <format>
#include <memory>
#include <utility>

#include "ImGuiOverlay.hpp"
#include "Texture.hpp"
#include "UiTheme.hpp"
#include "imgui.h"

#include "MainMenu.hpp"
#include "Startup.hpp"

namespace mechapunk {
namespace {

// The splash art, committed with the game (task AJ3) and read like every
// other texture from the working directory. Linear, not Srgb: ImGui draws
// the values as stored, and an sRGB decode would hand the image to it dark.
constexpr const char* kSplashPath = "textures/splash.png";

// The buttons: a fixed-width stack, centred as one group.
constexpr float kButtonWidth = 260.0F;
constexpr float kMargin = 10.0F;

}  // namespace

MainMenu::MainMenu(GLFWwindow& window, const Options& options)
    : window_(&window), overlay_(std::make_unique<ImGuiOverlay>(window)) {
    theme::Apply();
    auto image = DecodeImage(kSplashPath, ColorSpace::Linear);
    if (image) {
        splashWidth_ = image->width;
        splashHeight_ = image->height;
        splash_ = std::make_unique<Texture2D>(std::move(*image));
    }
    saveAvailable_ = SaveAvailable(options);

    // The update check starts the moment the menu appears (task AJ4,
    // decision 9): once per start, on its own worker, never blocking the
    // menu. Every failure leaves the result "no update known" and is
    // logged; the destructor joins the worker before the result goes.
    updateCheck_ = std::jthread([this] {
        UpdateCheckResult result = CheckLatestRelease();
        const std::scoped_lock lock(updateMutex_);
        update = result;
    });
}

MainMenu::~MainMenu() {
    // The overlay restores the window's GLFW callbacks while the GL context
    // is current, as its rule says; main destroys the window after this.
    overlay_.reset();
    // The update worker is joined by its own destruction, before the
    // result and the mutex it wrote to go (the members are declared in the
    // order they die).
}

void MainMenu::DrawFrame() {
    overlay_->BeginFrame();
    const ImGuiIO& io = ImGui::GetIO();
    ImGui::SetNextWindowPos({0.0F, 0.0F});
    ImGui::SetNextWindowSize(io.DisplaySize);
    ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.0F, 0.0F, 0.0F, 1.0F));
    ImGui::Begin("menu", nullptr,
                 ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize |
                     ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoScrollbar |
                     ImGuiWindowFlags_NoSavedSettings);

    // The splash covering the window: scaled to fill it while keeping its
    // ratio, centred, and cut where the window's ratio differs. The
    // decoded pixels are bottom-left first - the engine's upload order,
    // where v = 0 is the bottom row - while ImGui draws top-down and takes
    // v = 0 at the top of the image, so the UVs go upside down or the art
    // shows inverted.
    if (splash_ != nullptr) {
        const float scale =
            std::max(io.DisplaySize.x / splashWidth_,
                     io.DisplaySize.y / splashHeight_);
        const ImVec2 size{splashWidth_ * scale, splashHeight_ * scale};
        ImGui::SetCursorPos(
            ImVec2{(io.DisplaySize.x - size.x) * 0.5F,
                   (io.DisplaySize.y - size.y) * 0.5F});
        ImGui::Image((ImTextureID)(std::intptr_t)splash_->GetTextureID(), size,
                     ImVec2{0.0F, 1.0F}, ImVec2{1.0F, 0.0F});
    }

    // The buttons, centred as one group.
    const MenuLayout layout = MenuLayoutFor(saveAvailable_);
    const float buttonHeight = ImGui::GetFrameHeight();
    const float gap = ImGui::GetStyle().ItemSpacing.y;
    const float groupHeight = 3.0F * buttonHeight + 2.0F * gap;
    float y = std::max(0.0F, (io.DisplaySize.y - groupHeight) * 0.5F);
    const float x = (io.DisplaySize.x - kButtonWidth) * 0.5F;

    ImGui::BeginDisabled(!layout.canContinue);
    ImGui::SetCursorPos(ImVec2{x, y});
    if (ImGui::Button("Continue", ImVec2{kButtonWidth, 0.0F})) {
        choice_ = {.proceed = true, .startNew = false};
        decided_ = true;
    }
    ImGui::EndDisabled();
    y += buttonHeight + gap;

    ImGui::SetCursorPos(ImVec2{x, y});
    if (ImGui::Button("New Game", ImVec2{kButtonWidth, 0.0F})) {
        if (layout.confirmNewGame) {
            ImGui::OpenPopup("New game?");
        } else {
            choice_ = {.proceed = true, .startNew = true};
            decided_ = true;
        }
    }
    y += buttonHeight + gap;

    ImGui::SetCursorPos(ImVec2{x, y});
    if (ImGui::Button("Quit", ImVec2{kButtonWidth, 0.0F})) {
        choice_ = {.proceed = false, .startNew = false};
        decided_ = true;
    }

    // The New Game confirmation: the city is overwritten at the next save,
    // not at the click, so the question says so.
    if (ImGui::BeginPopupModal("New game?", nullptr,
                               ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::Text("A city exists. Starting a new one overwrites it");
        ImGui::Text("the next time the game saves.");
        const bool start = ImGui::Button("Start a new city");
        ImGui::SameLine();
        const bool stay = ImGui::Button("Stay");
        if (start || stay) {
            ImGui::CloseCurrentPopup();
            if (NewGameOutcomeFor(start) == NewGameOutcome::Start) {
                choice_ = {.proceed = true, .startNew = true};
                decided_ = true;
            }
        }
        ImGui::EndPopup();
    }

    // The update check's answer (task AJ4): a newer version stands, the
    // menu says so while the player reads it. Task AJ5 gives this line the
    // button that takes the update; until then it only speaks.
    UpdateCheckResult check;
    {
        const std::scoped_lock lock(updateMutex_);
        check = update;
    }
    if (check.answered && check.updateAvailable) {
        const std::string line =
            std::format("Update available: Mechapunk {}", check.latestVersion);
        const ImVec2 lineSize = ImGui::CalcTextSize(line.c_str());
        ImGui::SetCursorPos(ImVec2{(io.DisplaySize.x - lineSize.x) * 0.5F,
                                   y + buttonHeight + gap});
        ImGui::TextColored(theme::kGreen, "%s", line.c_str());
    }

    // The version in the corner, as the City window's line reads it.
    const std::string version =
        std::format("Mechapunk {}", MECHAPUNK_RELEASE_VERSION);
    const ImVec2 textSize = ImGui::CalcTextSize(version.c_str());
    ImGui::SetCursorPos(ImVec2{io.DisplaySize.x - textSize.x - kMargin,
                               io.DisplaySize.y - textSize.y - kMargin});
    ImGui::TextDisabled("%s", version.c_str());

    ImGui::End();
    ImGui::PopStyleColor();
    overlay_->Render();
}

MenuChoice MainMenu::Run() {
    while (!decided_ && !glfwWindowShouldClose(window_)) {
        DrawFrame();
        glfwSwapBuffers(window_);
        glfwPollEvents();
    }
    return choice_;
}

}  // namespace mechapunk
