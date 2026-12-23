// The main menu (task AJ3): the splash art filling the window - cut where
// the ratios differ - with the buttons over it, Continue, New Game - asking
// first when a save exists - Settings, whose screen takes the buttons'
// place (REQ-267), Quit, and the version in the corner. The loop mirrors
// the loading screen's: one opaque full-screen ImGui window, drawn,
// swapped, polled.

#include <glad/gl.h>
// glad goes first
#include <GLFW/glfw3.h>

#include <algorithm>
#include <cstdint>
#include <format>
#include <memory>
#include <stop_token>
#include <utility>

#include "ImGuiOverlay.hpp"
#include "Texture.hpp"
#include "UiTheme.hpp"
#include "imgui.h"

#include "MainMenu.hpp"
#include "Startup.hpp"

#include "mechapunk/sim/Save.hpp"

namespace mechapunk {
namespace {

// The splash art, committed with the game (task AJ3) and read like every
// other texture from the working directory. Linear, not Srgb: ImGui draws
// the values as stored, and an sRGB decode would hand the image to it dark.
constexpr const char* kSplashPath = "textures/splash.png";

// The buttons: a fixed-width stack, centred as one group.
constexpr float kButtonWidth = 260.0F;
constexpr float kMargin = 10.0F;

// The settings screen's dark backing, which lets the splash through.
constexpr ImVec4 kSettingsBacking{0.02F, 0.03F, 0.05F, 0.85F};

// The name over the buttons: the game's, in the title face - the UI font at
// a size that reads across the splash - with the neon fringes the art wears.
constexpr const char* kTitle = "MECHAPUNK";
constexpr float kTitleFontSize = 64.0F;
constexpr float kTitleFringe = 2.0F;

}  // namespace

MainMenu::MainMenu(GLFWwindow& window, const Options& options,
                   GraphicsSettings& graphicsSettings)
    : window_(&window), options_(options),
      graphicsSettings_(graphicsSettings) {
    // The update check starts the moment the menu appears (task AJ4,
    // decision 9): once per run, on its own worker, never blocking the
    // menu. Every failure leaves the result "no update known" and is
    // logged; the destructor joins the worker before the result goes.
    updateCheck_ = std::jthread([this](std::stop_token stop) {
        UpdateCheckResult result = CheckLatestRelease(std::move(stop));
        const std::scoped_lock lock(updateMutex_);
        update = result;
    });
}

MainMenu::~MainMenu() {
    // Left standing only when a frame threw out of Run.
    CloseScreen();
    // Both at once, so the joins that follow - the workers' own destruction,
    // before the results and the mutexes they wrote to go - overlap.
    // REQ-269
    updateCheck_.request_stop();
    updateDownload_.request_stop();
}

void MainMenu::OpenScreen() {
    overlay_ = std::make_unique<ImGuiOverlay>(*window_);
    theme::Apply();
    // The title's face rides the same atlas as the UI's, at title size;
    // null when no font file exists, and PushFont takes null as the
    // default face, so the menu stands all the same without it.
    titleFont_ = theme::AddUiFont(kTitleFontSize);
    auto image = DecodeImage(kSplashPath, ColorSpace::Linear);
    if (image) {
        splashWidth_ = image->width;
        splashHeight_ = image->height;
        splash_ = std::make_unique<Texture2D>(std::move(*image));
    }
}

void MainMenu::CloseScreen() {
    // The overlay restores the window's GLFW callbacks while the GL context
    // is current, as its rule says; the font goes with its atlas.
    overlay_.reset();
    titleFont_ = nullptr;
    splash_.reset();
}

void MainMenu::StartDownload() {
    // The URLs ride in the check's answer, copied under its mutex: the
    // click that gets here means the answer arrived.
    std::string zipUrl;
    std::string sha256Url;
    {
        const std::scoped_lock lock(updateMutex_);
        zipUrl = update.zipUrl;
        sha256Url = update.sha256Url;
    }
    if (zipUrl.empty() || sha256Url.empty()) {
        return;
    }
    {
        const std::scoped_lock lock(updateFlowMutex_);
        flow_ = UpdateFlowState::Downloading;
    }
    // The download runs on a worker of its own (task AJ5, decision 10);
    // the assignment joins the worker before - at a retry its predecessor
    // has already finished, so the join is instant.
    updateDownload_ = std::jthread(
        [this, zipUrl = std::move(zipUrl),
         sha256Url = std::move(sha256Url)](std::stop_token stop) {
            const UpdateFlowState done =
                DownloadAndStageUpdate(zipUrl, sha256Url, std::move(stop));
            const std::scoped_lock lock(updateFlowMutex_);
            flow_ = done;
        });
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

    if (settingsOpen_) {
        DrawSettings();
    } else {
        DrawButtons();
    }

    // The version in the corner, as the City window's line reads it.
    // REQ-233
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

// The settings screen: the shared body in a column centred over the splash,
// scrolling when the window is shorter than it. Esc is Cancel, whatever
// control is being edited: the frame that sees it draws no control, so
// nothing writes to the draft after the cancel.
// REQ-266 REQ-267
void MainMenu::DrawSettings() {
    if (ImGui::IsKeyPressed(ImGuiKey_Escape, false)) {
        graphicsSettings_.Cancel();
        settingsOpen_ = false;
        return;
    }
    const ImVec2 display = ImGui::GetIO().DisplaySize;
    const float width = std::min(kSettingsWidth, display.x - 2.0F * kMargin);
    // Clear of the version's line at the bottom.
    const float maxHeight =
        std::max(1.0F, display.y - 2.0F * ImGui::GetFrameHeightWithSpacing() -
                           2.0F * kMargin);
    ImGui::SetCursorPos(
        ImVec2{(display.x - width) * 0.5F,
               std::max(kMargin, (display.y - settingsHeight_) * 0.5F)});
    ImGui::SetNextWindowSizeConstraints(ImVec2{width, 0.0F},
                                        ImVec2{width, maxHeight});
    ImGui::PushStyleColor(ImGuiCol_ChildBg, kSettingsBacking);
    ImGui::BeginChild("settings", ImVec2{width, 0.0F},
                      ImGuiChildFlags_AutoResizeY |
                          ImGuiChildFlags_AlwaysUseWindowPadding);
    ImGui::TextColored(theme::kTitle, "Settings");
    const SettingsScreenResult result = graphicsSettings_.DrawBody();
    ImGui::EndChild();
    ImGui::PopStyleColor();
    settingsHeight_ = ImGui::GetItemRectSize().y;
    if (result.action != SettingsAction::None) {
        settingsOpen_ = false;
    }
}

void MainMenu::DrawButtons() {
    const ImGuiIO& io = ImGui::GetIO();
    // The name over the buttons, the pair centred as one group.
    const MenuLayout layout = MenuLayoutFor(save_.state);
    const float buttonHeight = ImGui::GetFrameHeight();
    const float gap = ImGui::GetStyle().ItemSpacing.y;
    ImGui::PushFont(titleFont_);
    const ImVec2 titleSize = ImGui::CalcTextSize(kTitle);
    ImGui::PopFont();
    const float groupHeight = 4.0F * buttonHeight + 3.0F * gap;
    const float stackHeight = titleSize.y + 2.0F * gap + groupHeight;
    float y = std::max(0.0F, (io.DisplaySize.y - stackHeight) * 0.5F);
    const float x = (io.DisplaySize.x - kButtonWidth) * 0.5F;

    // The title: a cyan and a magenta copy nudged aside under the face, the
    // splash's neon fringing the name instead of a flat white one.
    const ImVec2 titlePos{(io.DisplaySize.x - titleSize.x) * 0.5F, y};
    ImGui::PushFont(titleFont_);
    ImGui::SetCursorPos(ImVec2{titlePos.x - kTitleFringe, titlePos.y});
    ImGui::TextColored(ImVec4{theme::kCyan.x, theme::kCyan.y, theme::kCyan.z,
                              0.45F},
                       "%s", kTitle);
    ImGui::SetCursorPos(ImVec2{titlePos.x + kTitleFringe, titlePos.y});
    ImGui::TextColored(ImVec4{theme::kMagenta.x, theme::kMagenta.y,
                              theme::kMagenta.z, 0.45F},
                       "%s", kTitle);
    ImGui::SetCursorPos(titlePos);
    ImGui::Text("%s", kTitle);
    ImGui::PopFont();
    y += titleSize.y + 2.0F * gap;

    ImGui::BeginDisabled(!layout.canContinue);
    ImGui::SetCursorPos(ImVec2{x, y});
    if (ImGui::Button("Continue", ImVec2{kButtonWidth, 0.0F})) {
        if (save_.state == SaveState::Stale) {
            // Decision 17: the version stands outside the window - the
            // warning comes before the city is left, not after.
            // REQ-240
            ImGui::OpenPopup("Old save?");
        } else {
            choice_ = {.proceed = true, .startNew = false};
            decided_ = true;
        }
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
    if (ImGui::Button("Settings", ImVec2{kButtonWidth, 0.0F})) {
        graphicsSettings_.Open();
        settingsOpen_ = true;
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

    // The stale save's warning (decision 17): the boot would refuse the
    // version, keep the save as .broken and start a new city - the menu
    // says so before the click instead of after it.
    if (ImGui::BeginPopupModal("Old save?", nullptr,
                               ImGuiWindowFlags_AlwaysAutoResize)) {
        const std::string window =
            sim::kOldestSupportedSaveVersion == sim::kCurrentSaveVersion
                ? std::to_string(sim::kCurrentSaveVersion)
                : std::format("{} to {}", sim::kOldestSupportedSaveVersion,
                              sim::kCurrentSaveVersion);
        ImGui::Text("This city was saved by version %llu; this game reads %s.",
                    static_cast<unsigned long long>(
                        save_.version.value_or(0)),
                    window.c_str());
        ImGui::Text("Continuing starts a new city - the old save");
        ImGui::Text("stays as .broken.");
        const bool start = ImGui::Button("Start a new city");
        ImGui::SameLine();
        const bool stay = ImGui::Button("Stay");
        if (start || stay) {
            ImGui::CloseCurrentPopup();
            if (start) {
                // The boot takes the continue path: it refuses the
                // version, keeps the save as .broken and generates the
                // new city (Startup.cpp).
                choice_ = {.proceed = true, .startNew = false};
                decided_ = true;
            }
        }
        ImGui::EndPopup();
    }

    // The update (task AJ5): the check's answer offers the Update button
    // while a newer version stands, and the line under it shows what the
    // click set in motion - downloading, staged (decision 14's updater
    // exe applies it when the game closes) or failed (the log says why).
    UpdateCheckResult check;
    {
        const std::scoped_lock lock(updateMutex_);
        check = update;
    }
    UpdateFlowState flow;
    {
        const std::scoped_lock lock(updateFlowMutex_);
        flow = flow_;
    }
    if (check.answered && check.updateAvailable) {
        const bool downloading = flow == UpdateFlowState::Downloading;
        const float updateY = y + buttonHeight + 2.0F * gap;
        if (flow != UpdateFlowState::Staged) {
            // Greyed out while the download runs; after a failure it is
            // the way to try again.
            ImGui::BeginDisabled(downloading);
            ImGui::SetCursorPos(ImVec2{x, updateY});
            const std::string label =
                std::format("Update to {}", check.latestVersion);
            if (ImGui::Button(label.c_str(), ImVec2{kButtonWidth, 0.0F})) {
                StartDownload();
            }
            ImGui::EndDisabled();
        }
        const char* line = nullptr;
        ImVec4 lineColor = theme::kInfo;
        if (downloading) {
            line = "Downloading the update ...";
        } else if (flow == UpdateFlowState::Staged) {
            line = "Update staged - applies when the game closes.";
            lineColor = theme::kGood;
        } else if (flow == UpdateFlowState::Failed) {
            line = "Update failed - see the log.";
            lineColor = theme::kWarning;
        }
        if (line != nullptr) {
            const ImVec2 lineSize = ImGui::CalcTextSize(line);
            ImGui::SetCursorPos(ImVec2{(io.DisplaySize.x - lineSize.x) * 0.5F,
                                       updateY + buttonHeight + gap});
            ImGui::TextColored(lineColor, "%s", line);
        }
    }
}

// REQ-269
MenuChoice MainMenu::Run() {
    // Each visit starts over: the save as the last city left it, no choice
    // made and the buttons showing.
    OpenScreen();
    save_ = ReadSaveStanding(options_);
    decided_ = false;
    choice_ = {};
    settingsOpen_ = false;
    while (!decided_ && !glfwWindowShouldClose(window_)) {
        DrawFrame();
        glfwSwapBuffers(window_);
        glfwPollEvents();
    }
    CloseScreen();
    return choice_;
}

}  // namespace mechapunk
