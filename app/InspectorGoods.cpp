// REQ-322
// The goods in a room, or in a robot's hands, on its page.

#include <cstddef>
#include <vector>

#include <imgui.h>

#include "GoodsLists.hpp"
#include "InspectorInternal.hpp"
#include "UiTheme.hpp"

namespace mechapunk {

void DrawGoods(const WorldFrame& frame, sim::EntityId place, const char* title) {
    if (frame.goodsAt != place) {
        return;  // The next frame has them.
    }
    const std::vector<GoodsRow> rows = GoodsRows(frame.goods);
    if (rows.empty()) {
        return;
    }
    theme::Section(title);
    if (!ImGui::BeginTable("goods", 3, ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerV)) {
        return;
    }
    ImGui::TableSetupColumn("Thing");
    ImGui::TableSetupColumn("Count", ImGuiTableColumnFlags_WidthFixed);
    ImGui::TableSetupColumn("Condition", ImGuiTableColumnFlags_WidthFixed);
    ImGui::TableHeadersRow();
    for (const GoodsRow& row : rows) {
        ImGui::TableNextRow();
        ImGui::TableNextColumn();
        ImGui::TextUnformatted(row.name.c_str());
        ImGui::TableNextColumn();
        ImGui::Text("%lld", static_cast<long long>(row.count));
        ImGui::TableNextColumn();
        ImGui::Text("%d%%", static_cast<int>(row.condition / 10));
    }
    ImGui::EndTable();
}

// REQ-323
void DrawCustoms(const WorldFrame& frame) {
    theme::Section("For sale from abroad");
    ImGui::TextWrapped("City Hall takes a fee of %lld%% of the price. Trains fill the shelf.",
                       static_cast<long long>(frame.settings.customs.feePercent));
    if (!ImGui::BeginTable("customs", 4, ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerV)) {
        return;
    }
    ImGui::TableSetupColumn("Thing");
    ImGui::TableSetupColumn("Left", ImGuiTableColumnFlags_WidthFixed);
    ImGui::TableSetupColumn("Cost", ImGuiTableColumnFlags_WidthFixed);
    ImGui::TableSetupColumn("Fee in it", ImGuiTableColumnFlags_WidthFixed);
    ImGui::TableHeadersRow();
    for (const CustomsRow& row : CustomsRows(frame.customs, frame.settings)) {
        ImGui::TableNextRow();
        ImGui::TableNextColumn();
        ImGui::TextUnformatted(row.name.c_str());
        for (const std::int64_t number : {row.count, row.price, row.fee}) {
            ImGui::TableNextColumn();
            ImGui::Text("%lld", static_cast<long long>(number));
        }
    }
    ImGui::EndTable();
}

}  // namespace mechapunk
