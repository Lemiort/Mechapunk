// REQ-322
#include "GoodsLists.hpp"

#include <algorithm>
#include <cctype>
#include <cstddef>
#include <format>
#include <map>
#include <tuple>

namespace mechapunk {
namespace {

std::string NameOf(const sim::Item& item) {
    std::string name{item.design.empty() ? sim::RulesOf(item.kind).name : std::string_view{item.design}};
    if (item.quality != sim::Quality::Plain) {
        name = std::string{sim::QualityName(item.quality)} + " " + name;
    }
    if (!name.empty()) {
        name.front() = static_cast<char>(std::toupper(static_cast<unsigned char>(name.front())));
    }
    return name;
}

}  // namespace

std::vector<GoodsRow> GoodsRows(std::span<const sim::Item> items) {
    std::map<std::tuple<sim::ItemKind, sim::Quality, std::string>, GoodsRow> rows;
    for (const sim::Item& item : items) {
        if (item.place == sim::ItemPlace::Worn || item.count == 0) {
            continue;
        }
        const auto [row, isNew] =
            rows.try_emplace({item.kind, item.quality, item.design}, GoodsRow{.name = NameOf(item), .condition = item.condition});
        row->second.count += item.count;
        row->second.condition = std::min(row->second.condition, item.condition);
        if (item.maker.IsValid() && item.madeAt >= row->second.madeAt) {
            row->second.maker = item.maker;
            row->second.madeAt = item.madeAt;
        }
    }
    std::vector<GoodsRow> list;
    list.reserve(rows.size());
    for (auto& [key, row] : rows) {
        list.push_back(std::move(row));
    }
    return list;
}

// REQ-324
std::string BatchText(const sim::Batch& batch, const sim::SimSettings& settings) {
    if (batch.units == 0) {
        return "nothing, there is no room for more";
    }
    const std::string_view name = batch.design.empty() ? sim::RulesOf(batch.kind).name : std::string_view{batch.design};
    return std::format("{} x {}, {}% done", batch.units, name,
                       std::min<std::int64_t>(100, batch.minutesDone * 100 / sim::WorkOf(settings, batch)));
}

// REQ-325
std::vector<DeliveryRow> DeliveryRows(std::span<const sim::Delivery> deliveries) {
    std::vector<DeliveryRow> rows;
    for (const sim::DeliveryState state : {sim::DeliveryState::Carrying, sim::DeliveryState::Collecting, sim::DeliveryState::Waiting}) {
        for (const sim::Delivery& each : deliveries) {
            if (each.state != state) {
                continue;
            }
            const std::string_view name = each.design.empty() ? sim::RulesOf(each.kind).name : std::string_view{each.design};
            rows.push_back({.what = std::format("{} x {}", each.count, name),
                            .state = each.returned                                 ? "is taken back, it was not paid"
                                     : state == sim::DeliveryState::Carrying   ? "is carried"
                                     : state == sim::DeliveryState::Collecting ? "is being collected"
                                                                               : "waits for a courier",
                            .from = each.from,
                            .to = each.to,
                            .courier = each.courier});
        }
    }
    return rows;
}

// REQ-323
std::vector<CustomsRow> CustomsRows(const sim::StockCounts& shelf, const sim::SimSettings& settings) {
    std::vector<CustomsRow> rows;
    for (std::size_t at = 0; at != shelf.size(); ++at) {
        const auto kind = static_cast<sim::ItemKind>(at);
        if (shelf.at(at) == 0 && sim::ShelfOf(settings, kind) == 0) {
            continue;
        }
        const sim::Item one{.kind = kind};
        const std::int64_t price = sim::PriceOf(one);
        const std::int64_t fee = sim::FeeOn(price, settings.customs.feePercent);
        rows.push_back({.name = NameOf(one), .count = shelf.at(at), .price = price + fee, .fee = fee});
    }
    return rows;
}

}  // namespace mechapunk
