// REQ-322
// The goods in a room, or in a robot's hands, on its page.

#include <cstddef>
#include <optional>
#include <vector>

#include <imgui.h>

#include "GoodsLists.hpp"
#include "InspectorInternal.hpp"
#include "Links.hpp"
#include "UiTheme.hpp"

namespace mechapunk {

std::optional<InspectorRequest> DrawGoods(const WorldFrame& frame, const CityView& city, sim::EntityId place, const char* title) {
    std::optional<InspectorRequest> result;
    if (frame.goodsAt != place) {
        return result;  // The next frame has them.
    }
    const std::vector<GoodsRow> rows = GoodsRows(frame.goods);
    if (rows.empty()) {
        return result;
    }
    theme::Section(title);
    if (!ImGui::BeginTable("goods", 4, ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerV)) {
        return result;
    }
    ImGui::TableSetupColumn("Thing");
    ImGui::TableSetupColumn("Count", ImGuiTableColumnFlags_WidthFixed);
    ImGui::TableSetupColumn("Condition", ImGuiTableColumnFlags_WidthFixed);
    ImGui::TableSetupColumn("Made by");
    ImGui::TableHeadersRow();
    int id = 0;
    for (const GoodsRow& row : rows) {
        ImGui::PushID(id++);
        ImGui::TableNextRow();
        ImGui::TableNextColumn();
        ImGui::TextUnformatted(row.name.c_str());
        ImGui::TableNextColumn();
        ImGui::Text("%lld", static_cast<long long>(row.count));
        ImGui::TableNextColumn();
        ImGui::Text("%d%%", static_cast<int>(row.condition / 10));
        // REQ-324
        ImGui::TableNextColumn();
        if (!row.maker.IsValid()) {
            ImGui::TextDisabled("-");
        } else if (city.Rooms().Find(row.maker)) {
            if (auto link = RoomLink(city, row.maker, "")) {
                result = link;
            }
        } else {
            ImGui::TextDisabled("a maker that is gone");
        }
        if (row.maker.IsValid()) {
            ImGui::TextDisabled("%s", sim::FormatTime(row.madeAt).c_str());
        }
        ImGui::PopID();
    }
    ImGui::EndTable();
    return result;
}

// REQ-324
void DrawMaker(const WorldFrame& frame, const sim::Room& room) {
    if (!sim::MakesGoods(room)) {
        return;
    }
    theme::Section("Makes goods");
    if (frame.goodsAt != room.id || !frame.batch) {
        ImGui::TextDisabled("Nothing yet: the work begins with the first shift");
        return;
    }
    ImGui::TextWrapped("Now: %s", BatchText(*frame.batch, frame.settings).c_str());
    ImGui::Text("Made today: %lld", static_cast<long long>(frame.batch->madeToday));
    ImGui::TextDisabled("What waits for a buyer is listed below, with its own tools.");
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
