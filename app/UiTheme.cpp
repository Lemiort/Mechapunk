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
    ImGuiIO& io = ImGui::GetIO();
    for (const char* path : kFonts) {
        std::error_code error;
        if (!std::filesystem::exists(path, error)) {
            continue;
        }
        if (ImFont* font = io.Fonts->AddFontFromFileTTF(path, kFontSize)) {
            io.FontDefault = font;
            return;
        }
    }
    spdlog::warn("No UI font found; using ImGui's default");
}

void SetShape(ImGuiStyle& style) {
    // Hard edges and thin glowing borders.
    style.WindowRounding = 0.0F;
    style.ChildRounding = 0.0F;
    style.FrameRounding = 0.0F;
    style.PopupRounding = 0.0F;
    style.GrabRounding = 0.0F;
    style.TabRounding = 0.0F;
    style.ScrollbarRounding = 0.0F;
    style.WindowBorderSize = 1.0F;
    style.FrameBorderSize = 1.0F;
    style.PopupBorderSize = 1.0F;
    style.TabBorderSize = 1.0F;
    style.WindowPadding = ImVec2{10.0F, 8.0F};
    style.FramePadding = ImVec2{6.0F, 3.0F};
    style.ItemSpacing = ImVec2{8.0F, 5.0F};
    style.ScrollbarSize = 10.0F;
    style.GrabMinSize = 8.0F;
    style.WindowTitleAlign = ImVec2{0.0F, 0.5F};
    style.SeparatorTextBorderSize = 1.0F;
}

void SetColours(ImGuiStyle& style) {
    constexpr ImVec4 kText{0.84F, 0.96F, 1.0F, 1.0F};
    constexpr ImVec4 kTextDim{0.36F, 0.45F, 0.58F, 1.0F};
    constexpr ImVec4 kVoid{0.03F, 0.03F, 0.07F, 1.0F};
    constexpr ImVec4 kPanel{0.06F, 0.05F, 0.12F, 1.0F};
    constexpr ImVec4 kRaised{0.11F, 0.08F, 0.2F, 1.0F};
    ImVec4* c = style.Colors;
    c[ImGuiCol_Text] = kText;
    c[ImGuiCol_TextDisabled] = kTextDim;
    c[ImGuiCol_TextLink] = kLink;
    c[ImGuiCol_TextSelectedBg] = WithAlpha(kMagenta, 0.35F);
    c[ImGuiCol_WindowBg] = WithAlpha(kVoid, 0.9F);
    c[ImGuiCol_ChildBg] = WithAlpha(kPanel, 0.0F);
    c[ImGuiCol_PopupBg] = WithAlpha(kVoid, 0.96F);
    c[ImGuiCol_Border] = WithAlpha(kCyan, 0.45F);
    c[ImGuiCol_BorderShadow] = ImVec4{0.0F, 0.0F, 0.0F, 0.0F};
    c[ImGuiCol_FrameBg] = WithAlpha(kRaised, 0.8F);
    c[ImGuiCol_FrameBgHovered] = WithAlpha(kMagenta, 0.25F);
    c[ImGuiCol_FrameBgActive] = WithAlpha(kMagenta, 0.4F);
    c[ImGuiCol_TitleBg] = kPanel;
    c[ImGuiCol_TitleBgActive] = ImVec4{0.32F, 0.02F, 0.26F, 1.0F};
    c[ImGuiCol_TitleBgCollapsed] = WithAlpha(kPanel, 0.75F);
    c[ImGuiCol_MenuBarBg] = kPanel;
    c[ImGuiCol_ScrollbarBg] = WithAlpha(kVoid, 0.6F);
    c[ImGuiCol_ScrollbarGrab] = WithAlpha(kCyan, 0.3F);
    c[ImGuiCol_ScrollbarGrabHovered] = WithAlpha(kCyan, 0.55F);
    c[ImGuiCol_ScrollbarGrabActive] = WithAlpha(kCyan, 0.8F);
    c[ImGuiCol_CheckMark] = kCyan;
    c[ImGuiCol_SliderGrab] = WithAlpha(kCyan, 0.75F);
    c[ImGuiCol_SliderGrabActive] = kMagenta;
    c[ImGuiCol_Button] = WithAlpha(kCyan, 0.12F);
    c[ImGuiCol_ButtonHovered] = WithAlpha(kMagenta, 0.45F);
    c[ImGuiCol_ButtonActive] = WithAlpha(kMagenta, 0.7F);
    c[ImGuiCol_Header] = WithAlpha(kCyan, 0.18F);
    c[ImGuiCol_HeaderHovered] = WithAlpha(kMagenta, 0.35F);
    c[ImGuiCol_HeaderActive] = WithAlpha(kMagenta, 0.55F);
    c[ImGuiCol_Separator] = WithAlpha(kCyan, 0.3F);
    c[ImGuiCol_SeparatorHovered] = WithAlpha(kMagenta, 0.6F);
    c[ImGuiCol_SeparatorActive] = kMagenta;
    c[ImGuiCol_ResizeGrip] = WithAlpha(kCyan, 0.2F);
    c[ImGuiCol_ResizeGripHovered] = WithAlpha(kMagenta, 0.6F);
    c[ImGuiCol_ResizeGripActive] = kMagenta;
    c[ImGuiCol_InputTextCursor] = kCyan;
    c[ImGuiCol_Tab] = WithAlpha(kRaised, 0.9F);
    c[ImGuiCol_TabHovered] = WithAlpha(kMagenta, 0.5F);
    c[ImGuiCol_TabSelected] = ImVec4{0.36F, 0.04F, 0.3F, 1.0F};
    c[ImGuiCol_TabSelectedOverline] = kMagenta;
    c[ImGuiCol_TabDimmed] = kPanel;
    c[ImGuiCol_TabDimmedSelected] = kRaised;
    c[ImGuiCol_TabDimmedSelectedOverline] = WithAlpha(kMagenta, 0.5F);
    c[ImGuiCol_PlotLines] = kCyan;
    c[ImGuiCol_PlotLinesHovered] = kMagenta;
    c[ImGuiCol_PlotHistogram] = WithAlpha(kCyan, 0.85F);
    c[ImGuiCol_PlotHistogramHovered] = kMagenta;
    c[ImGuiCol_TableHeaderBg] = kRaised;
    c[ImGuiCol_TableBorderStrong] = WithAlpha(kCyan, 0.4F);
    c[ImGuiCol_TableBorderLight] = WithAlpha(kCyan, 0.15F);
    c[ImGuiCol_TableRowBg] = ImVec4{0.0F, 0.0F, 0.0F, 0.0F};
    c[ImGuiCol_TableRowBgAlt] = WithAlpha(kCyan, 0.04F);
    c[ImGuiCol_DragDropTarget] = kYellow;
    c[ImGuiCol_NavCursor] = kYellow;
    c[ImGuiCol_NavWindowingHighlight] = WithAlpha(kYellow, 0.7F);
    c[ImGuiCol_NavWindowingDimBg] = WithAlpha(kVoid, 0.5F);
    c[ImGuiCol_ModalWindowDimBg] = WithAlpha(kVoid, 0.6F);
}
}  // namespace

void Apply() {
    LoadFont();
    ImGuiStyle& style = ImGui::GetStyle();
    SetShape(style);
    SetColours(style);
}

}  // namespace mechapunk::theme
