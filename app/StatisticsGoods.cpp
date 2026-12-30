// REQ-327
// The Goods tab of the statistics window: what a day made, brought in, used up
// and sold abroad, what that did to the stock and to money, and which kinds of
// goods the city is short of.

#include "StatisticsInternal.hpp"

#include <algorithm>
#include <cstdint>
#include <format>
#include <string>
#include <vector>

#include <imgui.h>

#include "GoodsLists.hpp"

#include "mechapunk/sim/Economy.hpp"
#include "UiTheme.hpp"

namespace mechapunk {
namespace {

void DrawKinds(const std::vector<KindRow>& kinds) {
    theme::Section("Kinds, the shortest first");
    if (!ImGui::BeginTable("kinds", 7, ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerV)) {
        return;
    }
    ImGui::TableSetupColumn("Goods");
    for (const char* column : {"Made", "Imported", "Used or broken", "Exported", "In the city", "Rooms have"}) {
        ImGui::TableSetupColumn(column, ImGuiTableColumnFlags_WidthFixed);
    }
    ImGui::TableHeadersRow();
    for (const KindRow& row : kinds) {
        ImGui::TableNextRow();
        ImGui::TableNextColumn();
        ImGui::TextUnformatted(row.name.c_str());
        for (const std::int64_t number : {row.made, row.imported, row.gone, row.exported, row.stock}) {
            ImGui::TableNextColumn();
            ImGui::Text("%lld", static_cast<long long>(number));
        }
        ImGui::TableNextColumn();
        const std::string ready = row.readyPercent ? std::format("{}%{}", *row.readyPercent, row.isShort ? ", short" : "") : "-";
        if (row.isShort) {
            ImGui::TextColored(theme::kBad, "%s", ready.c_str());
        } else {
            ImGui::TextUnformatted(ready.c_str());
        }
    }
    ImGui::EndTable();
    ImGui::TextWrapped("\"Rooms have\": how much of what shops, venues, clinics, workplaces and warehouses should have is there. "
                       "\"In the city\" also counts what robots wear, carry and keep at home.");
}

}  // namespace

void DrawGoodsTrade(const std::vector<sim::DailyStats>& history, const WorldFrame& frame) {
    if (history.empty()) {
        ImGui::TextDisabled("Statistics start at the end of the first day.");
        return;
    }
    const sim::GoodsDay& day = history.back().goods;
    const sim::GoodsCount& all = day.all;
    theme::Section(std::format("Stock on day {}", history.back().day).c_str());
    if (BeginFacts("stock")) {
        Row("At the start of the day", std::format("{}", day.stock - all.Change()));
        Row("Made in the city", std::format("+{}", all.made));
        Row("Imported", std::format("+{}", all.imported));
        Row("Brought by newcomers", std::format("+{}", all.brought));
        Row("Used up / broken", std::format("-{} / -{}", all.used, all.broken));
        Row("Exported", std::format("-{}", all.exported));
        Row("Scrapped with robots / written off", std::format("-{} / -{}", all.scrapped, all.writtenOff));
        Row("At the end of the day", std::format("{}", day.stock));
        ImGui::EndTable();
    }
    theme::Section("Trade that day");
    if (BeginFacts("trade")) {
        Row("Sold to robots", std::format("{}", all.sold));
        Row("Shoppers in shops / at customs", std::format("{} / {}", day.shoppers, day.importers));
        Row("Guests served / found nothing left", std::format("{} / {}", day.guestsServed, day.guestsUnserved));
        Row("Makers earned", Credits(day.makerIncome));
        Row("Deliveries", std::format("{}, {} in time, for {}", day.deliveries, day.deliveriesInTime, Credits(day.courierFees)));
        Row("Imports took out of the city", Credits(day.importCost - day.customsFees));
        Row("Customs fees for City Hall", Credits(day.customsFees));
        Row("Exports brought in", Credits(day.exportIncome));
        ImGui::EndTable();
    }
    DrawKinds(frame.economy->kinds);
    theme::Section("By day");
    PlotCount("Made", history, [](const auto& d) { return d.goods.all.made; });
    PlotCount("Imported", history, [](const auto& d) { return d.goods.all.imported; });
    PlotCount("Exported", history, [](const auto& d) { return d.goods.all.exported; });
    PlotCount("Sold to robots", history, [](const auto& d) { return d.goods.all.sold; });
    PlotCount("Used up", history, [](const auto& d) { return d.goods.all.used; });
    PlotCount("Broken", history, [](const auto& d) { return d.goods.all.broken; });
    PlotCount("In the city", history, [](const auto& d) { return d.goods.stock; });
    PlotCount("Guests who found nothing left", history, [](const auto& d) { return d.goods.guestsUnserved; });
    const auto credits = [](double value) { return Credits(static_cast<std::int64_t>(value)); };
    Plot("Exports less imports", history,
         [](const auto& d) { return static_cast<double>(d.goods.exportIncome - (d.goods.importCost - d.goods.customsFees)); }, credits);
    Plot("Customs fees", history, [](const auto& d) { return static_cast<double>(d.goods.customsFees); }, credits);
}

}  // namespace mechapunk
