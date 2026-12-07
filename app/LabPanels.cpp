// The building lab's panels of building parameters (BuildingLab.cpp): the
// massing, the interiors' demand, the storey, the facade and the roof.

#include <array>
#include <cstddef>
#include <cstdint>

#include <imgui.h>

#include "LabPanels.hpp"

namespace mechapunk {
namespace {

// Sets `changed_` when a widget changed its value.
class Panel {
public:
    explicit Panel(KitParams& p) : p(p) {}
    bool Note(bool changed) {
        changed_ = changed_ || changed;
        return changed;
    }
    [[nodiscard]] bool Changed() const { return changed_; }

    void Massing() {
    if (ImGui::CollapsingHeader("Massing", ImGuiTreeNodeFlags_DefaultOpen)) {
        int podium = static_cast<int>(p.podiumFloors);
        if (Note(ImGui::SliderInt("podium floors", &podium, 1, 8))) {
            p.podiumFloors = static_cast<std::uint32_t>(podium);
        }
        Note(ImGui::SliderFloat("tower share of the lot", &p.towerShare, 0.2F, 0.9F));
        int shape = static_cast<int>(p.towerShape);
        if (Note(ImGui::Combo("megatower shape", &shape, "from the seed\0level\0pyramid\0ramp\0spiral\0"))) {
            p.towerShape = static_cast<TowerShape>(shape);
        }
        int window = static_cast<int>(p.homeWindow);
        if (Note(ImGui::Combo("cyberpunk homes' window", &window, "from the seed\0glass pods\0glass bands\0slits\0deep frames\0"))) {
            p.homeWindow = static_cast<HomeWindow>(window);
        }
        int every = static_cast<int>(p.setbackEvery);
        if (Note(ImGui::SliderInt("setback every (floors)", &every, 1, 30))) {
            p.setbackEvery = static_cast<std::uint32_t>(every);
        }
        Note(ImGui::SliderInt("setback step (m)", &p.setbackStep, 1, 8));
        Note(ImGui::SliderInt("wing width (m)", &p.wingWidth, 8, 30));
        int steps = static_cast<int>(p.crownSteps);
        if (Note(ImGui::SliderInt("ziggurat steps", &steps, 0, 4))) {
            p.crownSteps = static_cast<std::uint32_t>(steps);
        }
        ImGui::TextDisabled("Each style uses the ones its recipe needs.");
    }
    }

    void Interiors() {
        Note(ImGui::Checkbox("interiors", &p.interiors));
        if (p.interiors) {
            ImGui::TextDisabled("Homes wanted (the architect cuts as many as fit):");
            constexpr std::array kTypes{"studios", "one bedroom", "two bedrooms", "three bedrooms"};
            for (std::size_t type = 0; type < kTypes.size(); ++type) {
                int wanted = p.demand.at(type);
                if (Note(ImGui::SliderInt(kTypes.at(type), &wanted, 0, 200))) {
                    p.demand.at(type) = static_cast<std::uint16_t>(wanted);
                }
            }
            int shower = static_cast<int>(p.dormPerShower);
            if (Note(ImGui::SliderInt("dorm residents a shower", &shower, 1, 20))) {
                p.dormPerShower = static_cast<std::uint32_t>(shower);
            }
            int kitchen = static_cast<int>(p.dormPerKitchen);
            if (Note(ImGui::SliderInt("dorm residents a kitchen", &kitchen, 2, 40))) {
                p.dormPerKitchen = static_cast<std::uint32_t>(kitchen);
            }
        }
    }

    void Details(const StyleRules& rules) {
    if (ImGui::CollapsingHeader("Storey")) {
        Note(ImGui::SliderFloat("floor height", &p.floorHeight, 2.8F, 8.0F, "%.2f m"));
        Note(ImGui::SliderFloat("slab thickness", &p.slabThickness, 0.15F, 1.0F, "%.2f m"));
        Note(ImGui::SliderFloat("slab edge out", &p.slabProjection, 0.0F, 1.0F, "%.2f m"));
        Note(ImGui::SliderFloat("wall thickness", &p.wallThickness, 0.1F, 0.8F, "%.2f m"));
    }
    if (ImGui::CollapsingHeader("Facade")) {
        Note(ImGui::Checkbox("facade from the style", &p.kitFromStyle));
        if (!p.kitFromStyle) {
            int kit = static_cast<int>(p.kit);
            if (Note(ImGui::Combo("facade", &kit,
                                     "punched windows\0ribbon windows\0curtain wall\0structural grid\0glass with fins\0blank walls\0art deco piers\0"))) {
                p.kit = static_cast<FacadeKit>(kit);
            }
        } else {
            ImGui::Text("facade: %s", FacadeKitName(rules.kit));
        }
        Note(ImGui::SliderFloat("bay width", &p.bayWidth, 1.5F, 8.0F, "%.2f m"));
        Note(ImGui::SliderFloat("window width", &p.windowWidth, 0.4F, 6.0F, "%.2f m"));
        Note(ImGui::SliderFloat("sill", &p.sill, 0.0F, 1.5F, "%.2f m"));
        Note(ImGui::SliderFloat("head", &p.head, 1.5F, 6.0F, "%.2f m"));
        Note(ImGui::SliderFloat("pier width", &p.pierWidth, 0.1F, 1.5F, "%.2f m"));
        Note(ImGui::SliderFloat("pier depth (art deco)", &p.pierDepth, 0.0F, 1.2F, "%.2f m"));
        Note(ImGui::SliderFloat("glass recess", &p.glassRecess, 0.0F, 0.7F, "%.2f m"));
        Note(ImGui::SliderFloat("frame width", &p.frameWidth, 0.02F, 0.3F, "%.2f m"));
        Note(ImGui::SliderFloat("mullion spacing", &p.mullionSpacing, 0.0F, 4.0F, "%.2f m"));
        Note(ImGui::SliderFloat("fin depth", &p.finDepth, 0.1F, 2.0F, "%.2f m"));
        Note(ImGui::SliderFloat("fin width", &p.finWidth, 0.05F, 0.6F, "%.2f m"));
        Note(ImGui::SliderFloat("fin spacing", &p.finSpacing, 0.6F, 5.0F, "%.2f m"));
        Note(ImGui::SliderFloat("shopfront head", &p.shopfrontHead, 2.0F, 5.5F, "%.2f m"));
    }
    if (ImGui::CollapsingHeader("Roof")) {
        Note(ImGui::SliderFloat("parapet height", &p.parapetHeight, 0.0F, 2.5F, "%.2f m"));
        Note(ImGui::Checkbox("roof gear", &p.roofGear));
        Note(ImGui::SliderFloat("spire height", &p.spireHeight, 0.0F, 80.0F, "%.0f m"));
    }
    }

    KitParams& p;  // NOLINT(misc-non-private-member-variables-in-classes)

private:
    bool changed_{false};
};

}  // namespace

bool MassingPanel(KitParams& params) {
    Panel panel(params);
    panel.Massing();
    return panel.Changed();
}

bool InteriorPanel(KitParams& params) {
    Panel panel(params);
    panel.Interiors();
    return panel.Changed();
}

bool DetailPanels(KitParams& params) {
    Panel panel(params);
    panel.Details(RulesOf(params.style));
    return panel.Changed();
}

}  // namespace mechapunk
