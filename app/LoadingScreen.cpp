// The game's loading screen (LoadingScreen.hpp): a black window with the
// status of the step being loaded.

#include "LoadingScreen.hpp"

#include <glad/gl.h>
// glad goes first
#include <GLFW/glfw3.h>

#include <algorithm>

#include "imgui.h"

namespace mechapunk {

LoadingScreen::LoadingScreen(GLFWwindow& window)
    : window_(&window), overlay_(std::make_unique<ImGuiOverlay>(window)) {}

void LoadingScreen::Show(std::string_view status) {
    // The framebuffer holds the last frame until it is cleared, so the
    // screen is black behind the status.
    glClear(GL_COLOR_BUFFER_BIT);
    overlay_->BeginFrame();
    const ImGuiIO& io = ImGui::GetIO();
    ImGui::SetNextWindowPos({0.0F, 0.0F});
    ImGui::SetNextWindowSize(io.DisplaySize);
    ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.0F, 0.0F, 0.0F, 1.0F));
    ImGui::Begin("loading", nullptr,
                 ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize |
                     ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoScrollbar |
                     ImGuiWindowFlags_NoSavedSettings);
    ImGui::SetWindowFontScale(1.5F);
    const char* text = status.data();
    const char* end = text + status.size();
    const ImVec2 size = ImGui::CalcTextSize(text, end);
    ImGui::SetCursorPosX(std::max(0.0F, (io.DisplaySize.x - size.x) * 0.5F));
    ImGui::SetCursorPosY(std::max(0.0F, (io.DisplaySize.y - size.y) * 0.5F));
    ImGui::TextUnformatted(text, end);
    ImGui::End();
    ImGui::PopStyleColor();
    overlay_->Render();
    glfwSwapBuffers(window_);
    glfwPollEvents();
}

}  // namespace mechapunk