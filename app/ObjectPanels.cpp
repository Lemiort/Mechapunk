// REQ-260

#include "ObjectPanels.hpp"

#include <algorithm>
#include <format>
#include <set>

#include "KitLook.hpp"
#include "mechapunk/sim/Wardrobe.hpp"
#include "LabBuilding.hpp"
#include "ObjectLevels.hpp"
#include "SignAds.hpp"
#include "imgui.h"

namespace mechapunk {

namespace {

void SizeText(glm::vec3 meters) {
    ImGui::Text("%.2f x %.2f x %.2f m", static_cast<double>(meters.x), static_cast<double>(meters.y),
                static_cast<double>(meters.z));
}

// What a part or garment is in the city (REQ-295).
void DesignText(const sim::Design& design) {
    constexpr std::array<const char*, kRobotSlots> kSlots{"face",      "jaw",        "ears", "torso", "arms",
                                                          "left hand", "right hand", "legs", "hair"};
    constexpr std::array<const char*, 4> kStyles{"Standard", "Heavy", "Light", "Feminine"};
    ImGui::Text("%s", std::string(sim::ItemKindName(design.kind)).c_str());
    if (design.slot) {
        ImGui::Text("slot: %s", kSlots.at(static_cast<std::size_t>(*design.slot)));
    }
    if (design.style) {
        ImGui::Text("style: %s", kStyles.at(static_cast<std::size_t>(*design.style)));
    }
    ImGui::Text("base price: %u", design.basePrice);
    if (design.style) {
        ImGui::TextWrapped("Worn with every %s outfit.", kStyles.at(static_cast<std::size_t>(*design.style)));
    } else if (design.slot) {
        ImGui::TextWrapped(design.slot == sim::WardrobeSlot::Hair ? "Worn with any outfit that leaves the hair free."
                                                                  : "Worn with any outfit.");
    } else {
        std::string suits;
        for (const sim::Suit& suit : sim::Suits()) {
            if (std::ranges::contains(suit.garments, design.name)) {
                suits += suits.empty() ? "" : ", ";
                suits += suit.name;
            }
        }
        ImGui::TextWrapped("Outfits: %s", suits.c_str());
    }
}

}  // namespace

// REQ-294
bool LevelPanel(int& held, const LevelInfo& info) {
    ImGui::Begin("Objects");
    bool changed = false;
    const int count = static_cast<int>(info.names.size());
    if (count == 0) {
        ImGui::TextUnformatted("one level");
    } else {
        changed = ImGui::RadioButton("as in the game", &held, kLevelAsInGame);
        for (int level = 0; level < count; ++level) {
            ImGui::SameLine(0.0F, 8.0F);
            if (level % 3 == 0) {
                ImGui::NewLine();
            }
            changed |= ImGui::RadioButton(info.names[static_cast<std::size_t>(level)].c_str(), &held, level);
        }
        if (!ImGui::GetIO().WantTextInput && ImGui::IsKeyPressed(ImGuiKey_L, false)) {
            held = NextLevel(held, count);
            changed = true;
        }
        const int drawn = std::clamp(info.drawn, 0, count - 1);
        ImGui::Text("drawn: %s, %.0f m away (L: next)", info.names[static_cast<std::size_t>(drawn)].c_str(),
                    static_cast<double>(info.meters));
    }
    if (!info.note.empty()) {
        ImGui::TextWrapped("%s", info.note.c_str());
    }
    ImGui::End();
    return changed;
}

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

bool BuildingStatePanel(BuildingState& state, int topFloor, int floors, glm::vec3 sizeMeters) {
    ImGui::Begin("Objects");
    SizeText(sizeMeters);
    int stage = static_cast<int>(state.stage);
    bool changed = ImGui::RadioButton("finished", &stage, static_cast<int>(BuildingStage::Finished));
    changed |= ImGui::RadioButton("open at a floor", &stage, static_cast<int>(BuildingStage::Open));
    changed |= ImGui::RadioButton("going up or coming down", &stage, static_cast<int>(BuildingStage::Site));
    state.stage = static_cast<BuildingStage>(stage);
    if (state.stage == BuildingStage::Open) {
        changed |= ImGui::SliderInt("open floor", &state.openFloor, 0, std::max(0, topFloor - 1), "%d", ImGuiSliderFlags_AlwaysClamp);
        ImGui::TextWrapped("Floors above are hidden; the open floor's walls are cut at %.1f m.",
                           static_cast<double>(kCutHeight));
    } else if (state.stage == BuildingStage::Site) {
        changed |= ImGui::SliderInt("floors standing", &state.siteFloors, 0, floors, "%d", ImGuiSliderFlags_AlwaysClamp);
    }
    ImGui::End();
    return changed;
}

bool ObjectStatePanel(const Object& object, ObjectState& state, glm::vec3 sizeMeters) {
    bool changed = false;
    ImGui::Begin("Objects");
    ImGui::Text("%s%s", object.name.c_str(), object.used ? "" : " (unused)");
    if (!object.hasModel) {
        ImGui::TextUnformatted("no model yet");
    }
    if (object.kind != ObjectKind::Outfit) {
        SizeText(sizeMeters);
    }
    if (object.kind == ObjectKind::Design) {
        DesignText(sim::Designs().at(object.source));
    }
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
        changed = ImGui::SliderInt("poster", &state.poster, 0, kSignAds - 1, SignAdName(state.poster),
                                   ImGuiSliderFlags_AlwaysClamp);
    } else if (object.kind == ObjectKind::StationHall) {
        changed = ImGui::Checkbox("without its vault", &state.hallOpen);
    } else if (object.kind == ObjectKind::Train || object.kind == ObjectKind::IntercityTrain) {
        TrainChoice& train = state.train;
        if (object.kind == ObjectKind::Train) {
            changed = ImGui::RadioButton("one car", &train.cars, 1);
            ImGui::SameLine();
            changed |= ImGui::RadioButton("train of two", &train.cars, 2);
        }
        changed |= ImGui::SliderFloat("doors", &train.doors, 0.0F, 1.0F, "%.2f", ImGuiSliderFlags_AlwaysClamp);
        changed |= ImGui::Combo("side", &train.side, "right\0left\0");
        int lamps = static_cast<int>(train.lamps);
        changed |= ImGui::Combo("lamps", &lamps, "none\0head\0tail\0");
        train.lamps = static_cast<CarLamps>(lamps);
        changed |= ImGui::Checkbox("rolling", &train.rolling);
    } else if (object.kind == ObjectKind::Depot) {
        int roof = state.depotRoof ? 1 : 0;
        changed = ImGui::RadioButton("at the city's edge", &roof, 0);
        changed |= ImGui::RadioButton("on a roof", &roof, 1);
        state.depotRoof = roof == 1;
        changed |= ImGui::SliderInt("tracks", &state.depotSidings, 1, 8, "%d", ImGuiSliderFlags_AlwaysClamp);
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
