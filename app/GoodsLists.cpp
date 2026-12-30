// REQ-322
#include "GoodsLists.hpp"

#include <algorithm>
#include <cctype>
#include <cstddef>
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
            rows.try_emplace({item.kind, item.quality, item.design}, GoodsRow{NameOf(item), 0, item.condition});
        row->second.count += item.count;
        row->second.condition = std::min(row->second.condition, item.condition);
    }
    std::vector<GoodsRow> list;
    list.reserve(rows.size());
    for (auto& [key, row] : rows) {
        list.push_back(std::move(row));
    }
    return list;
}

}  // namespace mechapunk
