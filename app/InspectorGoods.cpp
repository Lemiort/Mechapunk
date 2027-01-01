// REQ-322
// The goods in a room, or in a robot's hands, on its page.

#include <cstddef>
#include <optional>
#include <algorithm>
#include <cstdint>
#include <format>
#include <numeric>
#include <span>
#include <string>
#include <vector>

#include <imgui.h>

#include "GoodsLists.hpp"
#include "InspectorInternal.hpp"
#include "Links.hpp"
#include "UiTheme.hpp"

namespace mechapunk {

namespace {

std::optional<InspectorRequest> DrawRows(const CityView& city, std::span<const GoodsRow> rows) {
    std::optional<InspectorRequest> result;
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

}  // namespace

std::optional<InspectorRequest> DrawGoods(const WorldFrame& frame, const CityView& city, sim::EntityId place, const char* title) {
    if (frame.goodsAt != place) {
        return std::nullopt;  // The next frame has them.
    }
    const std::vector<GoodsRow> rows = GoodsRows(frame.goods);
    if (rows.empty()) {
        return std::nullopt;
    }
    if (title != nullptr) {
        theme::Section(title);
    }
    return DrawRows(city, rows);
}

// REQ-357
std::optional<InspectorRequest> DrawBox(const BoxId& box, const WorldFrame& frame, const CityView& city) {
    std::optional<InspectorRequest> result;
    const SeenBox* seen = city.FindBox(box);
    const bool bottle = seen != nullptr && seen->ornament == Ornament::Bottle;
    Title(bottle ? std::string{"Bottle"} : std::format("Box: {}", sim::RulesOf(box.kind).name));
    ImGui::TextUnformatted("In");
    ImGui::SameLine();
    if (auto link = city.Rooms().Find(box.place) ? RoomLink(city, box.place, "") : BuildingLink(city, box.place, "")) {
        result = link;
    }
    if (seen == nullptr) {
        ImGui::TextWrapped("This box is gone: what was in it has been sold, used or taken away.");
        return result;
    }
    const std::int64_t full = InCarton(box.kind);
    if (!bottle && seen->units > full) {
        const std::string name{sim::RulesOf(box.kind).name};
        const std::string many = box.kind == sim::ItemKind::Coolant ? "units of coolant"
                                 : name.ends_with('y')              ? name.substr(0, name.size() - 1) + "ies"
                                                                    : name + "s";
        ImGui::TextWrapped("This box stands for %lld %s. The room has too many goods to draw every box.",
                           static_cast<long long>(seen->units), many.c_str());
    } else if (!bottle) {
        ImGui::Text("%lld of %lld inside%s", static_cast<long long>(seen->units), static_cast<long long>(full),
                    seen->ornament == Ornament::CartonOpen ? ", opened" : "");
    }
    if (!frame.box || frame.box->place != box.place || frame.box->kind != box.kind) {
        return result;  // The next frame has them.
    }
    const std::vector<sim::Item> things = ThingsIn(frame.boxed, seen->first, seen->units);
    const auto known = std::accumulate(things.begin(), things.end(), std::int64_t{0}, [](std::int64_t sum, const sim::Item& item) { return sum + item.count; });
    const auto worth = std::accumulate(things.begin(), things.end(), std::int64_t{0},
                                       [](std::int64_t sum, const sim::Item& item) { return sum + (sim::PriceOf(item) * item.count); });
    if (!things.empty()) {
        theme::Section("Inside");
        if (auto link = DrawRows(city, GoodsRows(things))) {
            result = link;
        }
        ImGui::Text("Worth %lld cr", static_cast<long long>(worth));
    }
    const auto room = city.Rooms().Find(box.place);
    if (const std::int64_t abroad = seen->units - known; abroad > 0 && room && room->room->kind == sim::RoomKind::Customs) {
        ImGui::Text("%lld from abroad, for sale", static_cast<long long>(abroad));
    }
    return result;
}

std::optional<InspectorRequest> DrawBackpack(const WorldFrame& frame, const CityView& city, sim::EntityId courier) {
    if (frame.goodsAt != courier) {
        return std::nullopt;  // The next frame has them.
    }
    theme::Section("Backpack");
    ImGui::TextUnformatted(BackpackText(frame.goods, frame.settings.delivery.loadUnits).c_str());
    return DrawGoods(frame, city, courier, nullptr);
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

// REQ-325
std::optional<InspectorRequest> DrawDeliveries(const WorldFrame& frame, const CityView& city, sim::EntityId place) {
    std::optional<InspectorRequest> result;
    const auto room = city.Rooms().Find(place);
    const bool depot = room && room->room->kind == sim::RoomKind::CourierDepot;
    if (depot) {
        theme::Section("Couriers");
        ImGui::TextWrapped("They carry goods between makers, warehouses, shops and customs, for %lld cr a delivery.",
                           static_cast<long long>(frame.courierFee));
    } else if (room && sim::IsWarehouse(*room->room)) {
        theme::Section("Warehouse");
        ImGui::TextWrapped("It buys from the city's makers and sells to whoever runs short, for %lld%% more.",
                           static_cast<long long>(frame.settings.goods.warehouseMarginPercent));
        if (frame.goodsAt == place && frame.warehouse) {
            for (const std::string& line : WarehouseLines(*frame.warehouse, *room->room, frame.settings.goods)) {
                ImGui::TextWrapped("%s", line.c_str());
            }
        }
    }
    if (frame.goodsAt != place || frame.deliveries.empty()) {
        return result;
    }
    const std::vector<DeliveryRow> rows = DeliveryRows(frame.deliveries);
    theme::Section("Deliveries");
    // Customs has hundreds of them some days.
    constexpr std::size_t kVisible = 6;
    const bool many = rows.size() > kVisible;
    const ImVec2 size{0.0F, many ? static_cast<float>(kVisible * 3) * ImGui::GetTextLineHeightWithSpacing() : 0.0F};
    if (!ImGui::BeginTable("deliveries", 3, ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerV | (many ? ImGuiTableFlags_ScrollY : 0), size)) {
        return result;
    }
    ImGui::TableSetupColumn("Goods");
    ImGui::TableSetupColumn("From");
    ImGui::TableSetupColumn("To");
    ImGui::TableHeadersRow();
    const auto roomCell = [&](sim::EntityId id, const char* which) {
        ImGui::TableNextColumn();
        if (id == place) {
            ImGui::TextDisabled("here");
        } else if (city.Rooms().Find(id)) {
            ImGui::PushID(which);
            if (auto link = RoomLink(city, id, "")) {
                result = link;
            }
            ImGui::PopID();
        } else {
            ImGui::TextDisabled("a place that is gone");
        }
    };
    int id = 0;
    for (const DeliveryRow& row : rows) {
        ImGui::PushID(id++);
        ImGui::TableNextRow();
        ImGui::TableNextColumn();
        ImGui::TextUnformatted(row.what.c_str());
        ImGui::TextDisabled("%s", row.state.c_str());
        if (row.courier.IsValid() && row.courier != place) {
            if (auto link = RobotLink(Name(frame, row.courier), ShowRobot(frame, city, row.courier))) {
                result = link;
            }
        }
        roomCell(row.from, "from");
        roomCell(row.to, "to");
        ImGui::PopID();
    }
    ImGui::EndTable();
    return result;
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
