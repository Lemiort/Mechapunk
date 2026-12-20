#include "UiTheme.hpp"

#include <spdlog/spdlog.h>

#include <array>
#include <filesystem>

namespace mechapunk::theme {

namespace {
constexpr float kFontSize = 17.0F;
// The first font found is used: a squared, technical face if the system has
// one, else the one the build copies next to the game.
constexpr std::array kFonts{
    "C:/Windows/Fonts/bahnschrift.ttf",
    "fonts/Roboto-Medium.ttf",
};

constexpr ImVec4 WithAlpha(ImVec4 colour, float alpha) {
    return ImVec4{colour.x, colour.y, colour.z, alpha};
}

void LoadFont() {
    if (ImFont* font = AddUiFont(kFontSize)) {
        ImGui::GetIO().FontDefault = font;
        return;
    }
    spdlog::warn("No UI font found; using ImGui's default");
}

void SetShape(ImGuiStyle& style) {
    // Hard edges; panels draw their own frame (UiPanels.cpp).
    style.WindowRounding = 0.0F;
    style.ChildRounding = 0.0F;
    style.FrameRounding = 0.0F;
    style.PopupRounding = 0.0F;
    style.GrabRounding = 0.0F;
    style.TabRounding = 0.0F;
    style.ScrollbarRounding = 0.0F;
    style.WindowBorderSize = 0.0F;
    style.FrameBorderSize = 1.0F;
    style.PopupBorderSize = 1.0F;
    style.TabBorderSize = 0.0F;
    style.WindowPadding = ImVec2{10.0F, 8.0F};
    style.FramePadding = ImVec2{6.0F, 3.0F};
    style.ItemSpacing = ImVec2{8.0F, 5.0F};
    style.ScrollbarSize = 10.0F;
    style.GrabMinSize = 8.0F;
    style.WindowTitleAlign = ImVec2{0.0F, 0.5F};
    style.SeparatorTextBorderSize = 1.0F;
}

void SetColours(ImGuiStyle& style) {
    constexpr ImVec4 kText{0.93F, 0.9F, 0.88F, 1.0F};
    constexpr ImVec4 kTextDim{0.55F, 0.36F, 0.36F, 1.0F};
    constexpr ImVec4 kVoid{0.02F, 0.03F, 0.05F, 1.0F};
    constexpr ImVec4 kRaised{0.12F, 0.05F, 0.07F, 1.0F};
    constexpr ImVec4 kNone{0.0F, 0.0F, 0.0F, 0.0F};
    ImVec4* c = style.Colors;
    c[ImGuiCol_Text] = kText;
    c[ImGuiCol_TextDisabled] = kTextDim;
    c[ImGuiCol_TextLink] = kLink;
    c[ImGuiCol_TextSelectedBg] = WithAlpha(kRed, 0.35F);
    // Panels draw their own background (UiPanels.cpp).
    c[ImGuiCol_WindowBg] = WithAlpha(kVoid, 0.92F);
    c[ImGuiCol_ChildBg] = kNone;
    c[ImGuiCol_PopupBg] = WithAlpha(kVoid, 0.96F);
    c[ImGuiCol_Border] = WithAlpha(kRed, 0.55F);
    c[ImGuiCol_BorderShadow] = kNone;
    c[ImGuiCol_FrameBg] = WithAlpha(kRaised, 0.85F);
    c[ImGuiCol_FrameBgHovered] = WithAlpha(kRed, 0.22F);
    c[ImGuiCol_FrameBgActive] = WithAlpha(kRed, 0.38F);
    c[ImGuiCol_TitleBg] = kVoid;
    c[ImGuiCol_TitleBgActive] = kRaised;
    c[ImGuiCol_TitleBgCollapsed] = WithAlpha(kVoid, 0.75F);
    c[ImGuiCol_MenuBarBg] = kVoid;
    c[ImGuiCol_ScrollbarBg] = kNone;
    c[ImGuiCol_ScrollbarGrab] = WithAlpha(kRed, 0.35F);
    c[ImGuiCol_ScrollbarGrabHovered] = WithAlpha(kRed, 0.6F);
    c[ImGuiCol_ScrollbarGrabActive] = kRed;
    c[ImGuiCol_CheckMark] = kYellow;
    c[ImGuiCol_SliderGrab] = WithAlpha(kRed, 0.8F);
    c[ImGuiCol_SliderGrabActive] = kYellow;
    c[ImGuiCol_Button] = WithAlpha(kRed, 0.1F);
    c[ImGuiCol_ButtonHovered] = WithAlpha(kRed, 0.4F);
    c[ImGuiCol_ButtonActive] = WithAlpha(kYellow, 0.55F);
    c[ImGuiCol_Header] = WithAlpha(kRed, 0.16F);
    c[ImGuiCol_HeaderHovered] = WithAlpha(kRed, 0.32F);
    c[ImGuiCol_HeaderActive] = WithAlpha(kRed, 0.5F);
    c[ImGuiCol_Separator] = WithAlpha(kRed, 0.35F);
    c[ImGuiCol_SeparatorHovered] = WithAlpha(kYellow, 0.6F);
    c[ImGuiCol_SeparatorActive] = kYellow;
    c[ImGuiCol_ResizeGrip] = WithAlpha(kRed, 0.25F);
    c[ImGuiCol_ResizeGripHovered] = WithAlpha(kYellow, 0.6F);
    c[ImGuiCol_ResizeGripActive] = kYellow;
    c[ImGuiCol_InputTextCursor] = kYellow;
    c[ImGuiCol_Tab] = kNone;
    c[ImGuiCol_TabHovered] = WithAlpha(kRed, 0.3F);
    c[ImGuiCol_TabSelected] = WithAlpha(kRed, 0.22F);
    c[ImGuiCol_TabSelectedOverline] = kYellow;
    c[ImGuiCol_TabDimmed] = kNone;
    c[ImGuiCol_TabDimmedSelected] = WithAlpha(kRed, 0.12F);
    c[ImGuiCol_TabDimmedSelectedOverline] = WithAlpha(kYellow, 0.5F);
    c[ImGuiCol_PlotLines] = kCyan;
    c[ImGuiCol_PlotLinesHovered] = kYellow;
    c[ImGuiCol_PlotHistogram] = kCyan;
    c[ImGuiCol_PlotHistogramHovered] = kYellow;
    c[ImGuiCol_TableHeaderBg] = WithAlpha(kRed, 0.14F);
    c[ImGuiCol_TableBorderStrong] = WithAlpha(kRed, 0.45F);
    c[ImGuiCol_TableBorderLight] = WithAlpha(kRed, 0.15F);
    c[ImGuiCol_TableRowBg] = kNone;
    c[ImGuiCol_TableRowBgAlt] = WithAlpha(kRed, 0.04F);
    c[ImGuiCol_DragDropTarget] = kYellow;
    c[ImGuiCol_NavCursor] = kYellow;
    c[ImGuiCol_NavWindowingHighlight] = WithAlpha(kYellow, 0.7F);
    c[ImGuiCol_NavWindowingDimBg] = WithAlpha(kVoid, 0.5F);
    c[ImGuiCol_ModalWindowDimBg] = WithAlpha(kVoid, 0.6F);
}
}  // namespace

ImFont* AddUiFont(float size) {
    ImGuiIO& io = ImGui::GetIO();
    for (const char* path : kFonts) {
        std::error_code error;
        if (!std::filesystem::exists(path, error)) {
            continue;
        }
        if (ImFont* font = io.Fonts->AddFontFromFileTTF(path, size)) {
            return font;
        }
    }
    return nullptr;
}

void Apply() {
    LoadFont();
    ImGuiStyle& style = ImGui::GetStyle();
    SetShape(style);
    SetColours(style);
}

}  // namespace mechapunk::theme
