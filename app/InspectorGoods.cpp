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

}  // namespace mechapunk
