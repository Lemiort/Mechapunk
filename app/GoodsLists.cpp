// REQ-322
#include "GoodsLists.hpp"

#include "CartonShelves.hpp"
#include "mechapunk/sim/Warehouses.hpp"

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

// REQ-330
std::vector<std::string> WarehouseLines(const sim::WarehouseBooks& books, const sim::Room& room, const sim::GoodsSettings& goods) {
    const std::int64_t racks = static_cast<std::int64_t>(room.capacity) * goods.racksPerWorker;
    std::vector<std::string> lines{std::format("{} racks, room for {} cartons", racks, sim::RoomForGoods(goods, room) / kCartonUnits)};
    if (books.nights > 0) {
        lines.push_back(std::format("The whole warehouse yesterday: {} cr earned on {} cr of sales, {} cr wages, {} cr couriers; about {} cr a day this week",
                                    books.yesterday.income, books.yesterday.sales, books.yesterday.wages, books.yesterday.fees, books.profitAverage));
    }
    if (books.closing) {
        lines.emplace_back("Closing: it sells what it has and buys nothing more");
    } else if (books.lossNights > 0) {
        lines.push_back(std::format("Losing money for {} of the {} nights after which it closes", books.lossNights, goods.warehouseCloseNights));
    }
    return lines;
}

// REQ-357
std::vector<sim::Item> ThingsIn(std::span<const sim::Item> stored, std::int64_t first, std::int64_t units) {
    std::vector<sim::Item> things;
    std::int64_t at = 0;
    for (const sim::Item& item : stored) {
        const std::int64_t from = std::max(at, first);
        at += item.count;
        const std::int64_t count = std::min(at, first + units) - from;
        if (count > 0) {
            things.push_back(item);
            things.back().count = static_cast<std::uint32_t>(count);
        }
    }
    return things;
}

// REQ-327
std::vector<KindRow> KindRows(const sim::Trade& trade) {
    std::vector<KindRow> rows;
    for (std::size_t at = 0; at != sim::kItemKindCount; ++at) {
        const auto kind = static_cast<sim::ItemKind>(at);
        const sim::GoodsCount& count = trade.yesterday.Of(kind);
        const std::int64_t wanted = trade.wanted.at(at);
        if (wanted == 0 && trade.stock.at(at) == 0 && count == sim::GoodsCount{}) {
            continue;
        }
        std::optional<std::int64_t> percent;
        if (wanted > 0) {
            percent = trade.ready.at(at) * 100 / wanted;
        }
        rows.push_back({.name = NameOf(sim::Item{.kind = kind}),
                        .made = count.made,
                        .imported = count.imported,
                        .gone = count.used + count.broken,
                        .exported = count.exported,
                        .stock = trade.stock.at(at),
                        .readyPercent = percent,
                        .isShort = percent && *percent < 50});
    }
    std::ranges::stable_sort(rows, {}, [](const KindRow& row) { return row.readyPercent.value_or(101); });
    return rows;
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

std::string BackpackText(std::span<const sim::Item> goods, std::int64_t loadUnits) {
    std::int64_t used = 0;
    for (const sim::Item& item : goods) {
        used += item.place == sim::ItemPlace::Held ? sim::SpaceOf(item.kind) * item.count : 0;
    }
    if (used == 0) {
        return "The backpack is empty.";
    }
    return std::format("The backpack is {}% full.", std::clamp<std::int64_t>(100 * used / std::max<std::int64_t>(1, loadUnits), 1, 100));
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
