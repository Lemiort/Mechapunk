// The HUD shapes of the theme: panels, section headers and segmented bars,
// drawn with ImGui's draw lists over plain ImGui items.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string>
#include <string_view>
#include <vector>

#include "UiTheme.hpp"

namespace mechapunk::theme {

namespace {
constexpr float kChamfer = 14.0F;      // the cut corners
constexpr float kHeaderScale = 1.2F;   // title text against body text
constexpr float kScanlineStep = 3.0F;
constexpr float kSweepSpeed = 45.0F;   // pixels a second
constexpr float kSegment = 7.0F;       // a bar's cell, gap included
constexpr float kSegmentGap = 2.0F;

ImU32 Colour(ImVec4 colour, float alpha = 1.0F) {
    return ImGui::GetColorU32(ImVec4{colour.x, colour.y, colour.z, colour.w * alpha});
}

// The visible part of an ImGui label, upper-cased.
std::string Shout(std::string_view label) {
    if (const auto hidden = label.find("##"); hidden != std::string_view::npos) {
        label = label.substr(0, hidden);
    }
    std::string text{label};
    for (char& c : text) {
        if (c >= 'a' && c <= 'z') {
            c = static_cast<char>(c - 'a' + 'A');
        }
    }
    return text;
}

// A short code from the title, for the header tag.
std::string Tag(std::string_view title) {
    std::uint32_t hash = 2166136261U;
    for (const char c : title) {
        hash = (hash ^ static_cast<std::uint8_t>(c)) * 16777619U;
    }
    std::array<char, 16> text{};
    std::snprintf(text.data(), text.size(), "// %04X-%02X", hash & 0xFFFFU,
                  (hash >> 16U) & 0xFFU);
    return text.data();
}

float HeaderHeight() {
    return (ImGui::GetFontSize() * kHeaderScale) + 12.0F;
}

// The panel's outline: a rectangle with its top-right and bottom-left
// corners cut.
std::array<ImVec2, 6> Outline(ImVec2 min, ImVec2 max) {
    return {ImVec2{min.x, min.y},           ImVec2{max.x - kChamfer, min.y},
            ImVec2{max.x, min.y + kChamfer}, ImVec2{max.x, max.y},
            ImVec2{min.x + kChamfer, max.y}, ImVec2{min.x, max.y - kChamfer}};
}

void DrawScanlines(ImDrawList& draw, ImVec2 min, ImVec2 max, float top) {
    const ImU32 line = Colour(kRed, 0.035F);
    for (float y = top; y < max.y; y += kScanlineStep) {
        // Keep inside the bottom-left cut.
        const float cut = std::max(0.0F, y - (max.y - kChamfer));
        draw.AddLine(ImVec2{min.x + cut, y}, ImVec2{max.x, y}, line);
    }
    const float height = max.y - top;
    if (height > 0.0F) {
        const auto time = static_cast<float>(ImGui::GetTime());
        const float y = top + std::fmod(time * kSweepSpeed, height);
        const float cut = std::max(0.0F, y - (max.y - kChamfer));
        draw.AddRectFilledMultiColor(ImVec2{min.x + cut, y - 6.0F}, ImVec2{max.x, y},
                                     Colour(kCyan, 0.0F), Colour(kCyan, 0.0F),
                                     Colour(kCyan, 0.06F), Colour(kCyan, 0.06F));
    }
}

void DrawHeader(ImDrawList& draw, ImVec2 min, ImVec2 max, const char* title,
                float closeWidth) {
    const float header = HeaderHeight();
    const float bottom = min.y + header;
    draw.AddRectFilledMultiColor(min, ImVec2{max.x - kChamfer, bottom},
                                 Colour(kRed, 0.22F), Colour(kRed, 0.04F),
                                 Colour(kRed, 0.04F), Colour(kRed, 0.22F));
    // The yellow block at the title's left, the title and a blinking cursor.
    draw.AddRectFilled(ImVec2{min.x, min.y + 4.0F}, ImVec2{min.x + 4.0F, bottom - 4.0F},
                       Colour(kYellow));
    ImFont* font = ImGui::GetFont();
    const float size = ImGui::GetFontSize() * kHeaderScale;
    const std::string text = Shout(title);
    const ImVec2 at{min.x + 14.0F, min.y + ((header - size) * 0.5F)};
    draw.AddText(font, size, at, Colour(kRed), text.c_str());
    const ImVec2 extent = font->CalcTextSizeA(size, 1.0e6F, 0.0F, text.c_str());
    if (std::fmod(ImGui::GetTime(), 1.0) < 0.5) {
        draw.AddRectFilled(ImVec2{at.x + extent.x + 5.0F, at.y + 3.0F},
                           ImVec2{at.x + extent.x + 12.0F, at.y + size - 2.0F},
                           Colour(kRed, 0.8F));
    }
    // The tag, right-aligned before the close button.
    const std::string tag = Tag(title);
    const float tagSize = ImGui::GetFontSize() * 0.75F;
    const ImVec2 tagExtent = font->CalcTextSizeA(tagSize, 1.0e6F, 0.0F, tag.c_str());
    const float tagX = max.x - kChamfer - closeWidth - tagExtent.x - 8.0F;
    if (tagX > at.x + extent.x + 20.0F) {
        draw.AddText(font, tagSize, ImVec2{tagX, min.y + ((header - tagSize) * 0.5F)},
                     Colour(kRed, 0.45F), tag.c_str());
    }
    // The rule under the header, heavier under the title.
    draw.AddLine(ImVec2{min.x, bottom}, ImVec2{max.x, bottom}, Colour(kRed, 0.5F));
    draw.AddRectFilled(ImVec2{min.x, bottom - 1.0F},
                       ImVec2{min.x + extent.x + 22.0F, bottom + 2.0F}, Colour(kRed));
}

void DrawFrame(ImDrawList& draw, ImVec2 min, ImVec2 max) {
    const auto outline = Outline(min, max);
    draw.AddConvexPolyFilled(outline.data(), static_cast<int>(outline.size()),
                             ImGui::GetColorU32(ImGuiCol_WindowBg));
    DrawScanlines(draw, min, max, min.y + HeaderHeight());
    draw.AddPolyline(outline.data(), static_cast<int>(outline.size()), Colour(kRed, 0.6F),
                     ImDrawFlags_Closed, 1.0F);
    // Heavy strokes: along the top, on the cut corners, a bracket at the
    // bottom right, and ticks down the right side.
    draw.AddLine(min, ImVec2{min.x + 70.0F, min.y}, Colour(kRed), 3.0F);
    draw.AddLine(outline[1], outline[2], Colour(kYellow), 2.5F);
    draw.AddLine(outline[4], outline[5], Colour(kRed), 2.5F);
    constexpr float kBracket = 22.0F;
    const std::array bracket{ImVec2{max.x - kBracket, max.y}, max,
                             ImVec2{max.x, max.y - kBracket}};
    draw.AddPolyline(bracket.data(), static_cast<int>(bracket.size()), Colour(kCyan), 0,
                     2.5F);
    for (float y = min.y + HeaderHeight() + 10.0F; y < max.y - kBracket - 6.0F; y += 14.0F) {
        draw.AddLine(ImVec2{max.x - 4.0F, y}, ImVec2{max.x, y}, Colour(kRed, 0.35F));
    }
}

// Draws an X button in the header; true when clicked.
bool CloseButton(ImVec2 min, ImVec2 max) {
    const float header = HeaderHeight();
    const float side = header - 10.0F;
    const ImVec2 at{max.x - kChamfer - side - 4.0F, min.y + 5.0F};
    ImGui::SetCursorScreenPos(at);
    const bool clicked = ImGui::InvisibleButton("##close", ImVec2{side, side});
    const bool hovered = ImGui::IsItemHovered();
    ImDrawList& draw = *ImGui::GetWindowDrawList();
    const ImVec2 end{at.x + side, at.y + side};
    if (hovered) {
        draw.AddRectFilled(at, end, Colour(kRed, 0.35F));
    }
    draw.AddRect(at, end, Colour(kRed, hovered ? 1.0F : 0.5F));
    const float inset = side * 0.3F;
    const ImU32 cross = Colour(hovered ? kYellow : kRed);
    draw.AddLine(ImVec2{at.x + inset, at.y + inset}, ImVec2{end.x - inset, end.y - inset},
                 cross, 1.5F);
    draw.AddLine(ImVec2{end.x - inset, at.y + inset}, ImVec2{at.x + inset, end.y - inset},
                 cross, 1.5F);
    return clicked;
}

// Whether each open panel put its body in a scrolling child.
std::vector<bool> panelBodies;
}  // namespace

bool BeginPanel(const char* title, bool* open, ImGuiWindowFlags flags) {
    const bool autoResize = (flags & ImGuiWindowFlags_AlwaysAutoResize) != 0;
    flags |= ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoBackground |
             ImGuiWindowFlags_NoCollapse;
    if (!autoResize) {
        flags |= ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse;
    }
    if (!ImGui::Begin(title, open, flags)) {
        panelBodies.push_back(false);
        return false;
    }
    const ImVec2 min = ImGui::GetWindowPos();
    const ImVec2 size = ImGui::GetWindowSize();
    const ImVec2 max{min.x + size.x, min.y + size.y};
    ImDrawList& draw = *ImGui::GetWindowDrawList();
    const ImVec2 start = ImGui::GetCursorScreenPos();
    draw.PushClipRect(min, max, false);
    DrawFrame(draw, min, max);
    const float closeWidth = open != nullptr ? HeaderHeight() : 0.0F;
    DrawHeader(draw, min, max, title, closeWidth);
    draw.PopClipRect();
    if (open != nullptr) {
        ImGui::PushClipRect(min, max, false);
        if (CloseButton(min, max)) {
            *open = false;
        }
        ImGui::PopClipRect();
    }
    // The body starts under the header.
    ImGui::SetCursorScreenPos(ImVec2{start.x, min.y + HeaderHeight() + 6.0F});
    panelBodies.push_back(!autoResize);
    if (!autoResize) {
        // Room at the bottom for the cut corner.
        ImGui::BeginChild("##body", ImVec2{0.0F, -kChamfer * 0.5F});
    }
    return true;
}

void EndPanel() {
    if (!panelBodies.empty()) {
        if (panelBodies.back()) {
            ImGui::EndChild();
        }
        panelBodies.pop_back();
    }
    ImGui::End();
}

void Section(const char* label) {
    ImGui::Spacing();
    const std::string text = Shout(label);
    const float height = ImGui::GetTextLineHeight() + 4.0F;
    const float width = std::max(ImGui::GetContentRegionAvail().x, 1.0F);
    const ImVec2 at = ImGui::GetCursorScreenPos();
    ImGui::Dummy(ImVec2{width, height});
    ImDrawList& draw = *ImGui::GetWindowDrawList();
    const float middle = at.y + (height * 0.5F);
    draw.AddRectFilled(ImVec2{at.x, middle - 3.0F}, ImVec2{at.x + 6.0F, middle + 3.0F},
                       Colour(kYellow));
    const ImVec2 textAt{at.x + 12.0F, at.y + 2.0F};
    draw.AddText(textAt, Colour(kRed), text.c_str());
    const float lineStart = textAt.x + ImGui::CalcTextSize(text.c_str()).x + 8.0F;
    const float lineEnd = at.x + width;
    if (lineStart < lineEnd - 20.0F) {
        draw.AddLine(ImVec2{lineStart, middle}, ImVec2{lineEnd - 18.0F, middle},
                     Colour(kRed, 0.4F));
        draw.AddLine(ImVec2{lineEnd - 18.0F, middle}, ImVec2{lineEnd - 12.0F, middle + 4.0F},
                     Colour(kRed, 0.4F));
        draw.AddRectFilled(ImVec2{lineEnd - 12.0F, middle + 2.0F},
                           ImVec2{lineEnd, middle + 5.0F}, Colour(kRed, 0.8F));
    }
}

void Bar(float fraction, ImVec2 size, const char* overlay) {
    fraction = std::clamp(std::isfinite(fraction) ? fraction : 0.0F, 0.0F, 1.0F);
    const float available = ImGui::GetContentRegionAvail().x;
    const float width = size.x > 0.0F    ? size.x
                        : size.x < 0.0F ? std::max(available + size.x, 4.0F)
                                        : ImGui::CalcItemWidth();
    const float height = size.y > 0.0F ? size.y : ImGui::GetFrameHeight();
    const ImVec2 min = ImGui::GetCursorScreenPos();
    ImGui::Dummy(ImVec2{width, height});
    const ImVec2 max{min.x + width, min.y + height};
    ImDrawList& draw = *ImGui::GetWindowDrawList();
    const ImVec4 fill = ImGui::GetStyleColorVec4(ImGuiCol_PlotHistogram);
    draw.AddRectFilled(min, max, Colour(fill, 0.08F));
    draw.AddRect(min, max, Colour(fill, 0.45F));
    // Cells, the last one partly lit.
    const float inner = width - 4.0F;
    const int cells = std::max(1, static_cast<int>(inner / kSegment));
    const float cell = inner / static_cast<float>(cells);
    const float lit = fraction * static_cast<float>(cells);
    for (int i = 0; i < cells && static_cast<float>(i) < lit; ++i) {
        const float x = min.x + 2.0F + (cell * static_cast<float>(i));
        const float part = std::min(1.0F, lit - static_cast<float>(i));
        draw.AddRectFilled(ImVec2{x, min.y + 3.0F},
                           ImVec2{x + cell - kSegmentGap, max.y - 3.0F},
                           Colour(fill, part < 1.0F ? 0.35F + (0.5F * part) : 0.9F));
    }
    std::array<char, 16> percent{};
    if (overlay == nullptr) {
        std::snprintf(percent.data(), percent.size(), "%.0f%%",
                      static_cast<double>(fraction * 100.0F));
        overlay = percent.data();
    }
    const ImVec2 extent = ImGui::CalcTextSize(overlay);
    const ImVec2 textAt{std::max(min.x + 6.0F, max.x - extent.x - 6.0F),
                        min.y + ((height - extent.y) * 0.5F)};
    // Dark backing so the text reads over lit cells.
    draw.AddRectFilled(ImVec2{textAt.x - 4.0F, min.y + 2.0F}, ImVec2{max.x - 2.0F, max.y - 2.0F},
                       IM_COL32(0, 0, 0, 170));
    draw.AddText(textAt, ImGui::GetColorU32(ImGuiCol_Text), overlay);
}

}  // namespace mechapunk::theme
