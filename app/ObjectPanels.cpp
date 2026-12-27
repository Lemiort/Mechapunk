// REQ-260

#include "ObjectPanels.hpp"

#include <algorithm>
#include <format>
#include <set>

#include "KitLook.hpp"
#include "SignAds.hpp"
#include "imgui.h"

namespace mechapunk {

const Object* ObjectListPanel(ListState& state, const Object* shown, const std::string& note) {
    const ImVec2 screen = ImGui::GetIO().DisplaySize;
    ImGui::SetNextWindowPos(ImVec2{screen.x - 330.0F, 10.0F}, ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2{320.0F, std::max(200.0F, screen.y - 20.0F)}, ImGuiCond_FirstUseEver);
    ImGui::Begin("Objects");
    if (!note.empty()) {
        ImGui::TextWrapped("%s", note.c_str());
    }
    ImGui::InputTextWithHint("##filter", "find by name", state.filter.data(), state.filter.size());
    ImGui::Checkbox("hide unused", &state.hideUnused);
    const std::vector<const Object*> found = SearchObjects(state.filter.data());
    const bool searching = state.filter.front() != '\0';
    const Object* clicked = nullptr;
    ImGui::BeginChild("list", ImVec2{0.0F, ImGui::GetContentRegionAvail().y * 0.65F});
    for (int index = 0; index < kObjectGroups; ++index) {
        const auto group = static_cast<ObjectGroup>(index);
        const auto wanted = [&](const Object* object) {
            return object->group == group && ObjectView::Offers(*object) && (!state.hideUnused || object->used);
        };
        if (std::ranges::none_of(found, wanted)) {
            continue;
        }
        if (searching) {
            ImGui::SetNextItemOpen(true);
        }
        if (!ImGui::CollapsingHeader(GroupName(group))) {
            continue;
        }
        for (const Object* object : found) {
            if (!wanted(object)) {
                continue;
            }
            const std::string label = std::format("{}{}{}##{}", object->name, object->used ? "" : " (unused)",
                                                  object->hasModel ? "" : " (no model yet)", index);
            if (ImGui::Selectable(label.c_str(), object == shown)) {
                clicked = object;
            }
        }
    }
    ImGui::EndChild();
    ImGui::Separator();
    ImGui::End();
    return clicked;
}

bool ObjectStatePanel(const Object& object, ObjectState& state, glm::vec3 sizeMeters) {
    bool changed = false;
    ImGui::Begin("Objects");
    ImGui::Text("%s%s", object.name.c_str(), object.used ? "" : " (unused)");
    if (!object.hasModel) {
        ImGui::TextUnformatted("no model yet");
    }
    ImGui::Text("%.2f x %.2f x %.2f m", static_cast<double>(sizeMeters.x), static_cast<double>(sizeMeters.y),
                static_cast<double>(sizeMeters.z));
    if (object.kind == ObjectKind::Ornament && static_cast<Ornament>(object.source) >= Ornament::Bed) {
        // The colors the game upholsters and beds with.
        std::set<std::array<float, 3>> seen;
        for (std::uint32_t index = 0; index < 8; ++index) {
            const glm::vec3 color = UpholsteryColor(static_cast<Ornament>(object.source), index);
            if (!seen.insert({color.x, color.y, color.z}).second) {
                continue;
            }
            if (seen.size() > 1) {
                ImGui::SameLine();
            }
            ImGui::PushID(static_cast<int>(index));
            if (ImGui::ColorButton("upholstery", ImVec4{color.x, color.y, color.z, 1.0F})) {
                state.upholstery = static_cast<int>(index);
                changed = true;
            }
            ImGui::PopID();
        }
    } else if (object.kind == ObjectKind::Sign) {
        changed = ImGui::SliderInt("poster", &state.poster, 0, kSignAds - 1, SignAdName(state.poster));
    } else if (object.kind == ObjectKind::Park) {
        changed = ImGui::Combo("size", &state.parkSize, "small\0middle\0big\0");
        if (ImGui::InputInt("seed", &state.parkSeed)) {
            state.parkSeed = std::max(state.parkSeed, 1);
            changed = true;
        }
    }
    ImGui::End();
    return changed;
}

}  // namespace mechapunk
