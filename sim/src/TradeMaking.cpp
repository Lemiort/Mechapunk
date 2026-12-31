// What foundries, assembly lines and factories make
// (specs/012-goods-and-customs/, FR-010 to FR-013, research.md R6).
// REQ-324

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "TradeRules.hpp"
#include "mechapunk/sim/Careers.hpp"
#include "mechapunk/sim/Wardrobe.hpp"

namespace mechapunk::sim {
namespace {

// Things that do not stack are big: ten times the room, a tenth of a batch.
constexpr std::int64_t kBig = 10;

std::int64_t BatchOf(const SimSettings& settings, ItemKind kind) {
    const std::int64_t units = settings.goods.batchUnits;
    return RulesOf(kind).stacks ? units : (units + kBig - 1) / kBig;
}

// How many batches in a hundred come out fine or better, by the job level of
// the best robot on shift.
struct Skill {
    std::uint64_t superior;
    std::uint64_t fine;
};
constexpr std::array<Skill, kMaxJobLevel + 1> kSkills{{{0, 5}, {0, 10}, {2, 15}, {5, 25}}};

Quality QualityBy(std::uint8_t level, std::uint64_t roll) {
    const Skill& skill = kSkills.at(level);
    return roll < skill.superior               ? Quality::Superior
           : roll < skill.superior + skill.fine ? Quality::Fine
                                                : Quality::Plain;
}

}  // namespace

std::int64_t SpaceOf(ItemKind kind) { return RulesOf(kind).stacks ? 1 : kBig; }

bool MakesGoods(const Room& room) {
    return room.kind == RoomKind::Workspace &&
           (room.name.starts_with("Smelting Bay") || room.name.starts_with("Assembly Cell") ||
            room.name.starts_with("Production Line"));
}

std::int64_t WorkOf(ItemKind kind) {
    switch (kind) {
        case ItemKind::Snack:
        case ItemKind::Coolant: return 5;
        case ItemKind::Meal:
        case ItemKind::Plate:
        case ItemKind::Cup: return 8;
        case ItemKind::Bottle: return 10;
        case ItemKind::Wrench:
        case ItemKind::Baton: return 60;
        case ItemKind::Battery: return 90;
        case ItemKind::Welder: return 120;
        case ItemKind::Scanner: return 180;
        case ItemKind::BodyPart: return 240;
        default: return 0;
    }
}

std::int64_t WorkOf(const SimSettings& settings, const Batch& batch) {
    std::int64_t minutes = WorkOf(batch.kind);
    if (batch.kind == ItemKind::BodyPart) {
        // Legs and torsos take longer than a hand.
        const auto design = std::ranges::find(Designs(), std::string_view{batch.design}, &Design::name);
        if (design != Designs().end() && design->slot == WardrobeSlot::Legs) {
            minutes = 300;
        } else if (design != Designs().end() && design->slot == WardrobeSlot::Torso) {
            minutes = 480;
        }
    }
    return std::max<std::int64_t>(1, minutes * batch.units * settings.goods.workPercent / 100);
}

std::vector<TradeRules::Supply> TradeRules::Supplies() {
    std::vector<Supply> supplies;
    const auto find = [&](ItemKind kind, std::string_view design) {
        return std::ranges::find_if(supplies, [&](const Supply& each) {
            return each.good.kind == kind && each.good.design == design;
        });
    };
    std::vector<EntityId> places;
    for (const Building& building : state_.city.buildings) {
        for (const Room& room : building.rooms) {
            if (room.kind == RoomKind::Apartment) {
                continue;
            }
            const std::vector<GoodTarget> targets = IsWarehouse(room) ? WarehouseTargets(room) : TargetsOf(state_.settings.items, room);
            for (const GoodTarget& target : targets) {
                const auto found = find(target.good.kind, target.good.design);
                if (found != supplies.end()) {
                    found->target += target.count;
                } else {
                    supplies.push_back({.good = target.good, .target = target.count});
                }
            }
            if (!targets.empty() || MakesGoods(room) || IsWarehouse(room)) {
                places.push_back(room.id);
            }
        }
    }
    for (const EntityId place : places) {
        for (const std::uint32_t at : At(place)) {
            const Item& item = state_.items[at];
            if (const auto found = find(item.kind, item.design); found != supplies.end()) {
                found->have += item.count;
            }
        }
    }
    for (const Batch& batch : state_.trade.batches) {
        if (const auto found = find(batch.kind, batch.design); found != supplies.end()) {
            found->have += batch.units;
        }
    }
    std::erase_if(supplies, [](const Supply& each) { return each.target <= 0 || WorkOf(each.good.kind) == 0; });
    // Ties go to the lower kind; designs keep the order of their table.
    std::ranges::stable_sort(supplies, {}, [](const Supply& each) { return each.good.kind; });
    return supplies;
}

// REQ-327
void TradeRules::CountWants() {
    state_.trade.wanted = {};
    state_.trade.ready = {};
    for (const Building& building : state_.city.buildings) {
        for (const Room& room : building.rooms) {
            if (room.kind == RoomKind::Apartment) {
                continue;
            }
            // Room by room: what one has too much of fills no other's shelf.
            for (const GoodTarget& target : IsWarehouse(room) ? WarehouseTargets(room) : TargetsOf(state_.settings.items, room)) {
                const auto kind = static_cast<std::size_t>(target.good.kind);
                state_.trade.wanted.at(kind) += target.count;
                state_.trade.ready.at(kind) += std::min(Count(room.id, target.good), target.count);
            }
        }
    }
}

std::int64_t TradeRules::Spare(const Room& maker, const Good& good) {
    const std::int64_t own = ToolOf(maker) == good.kind ? static_cast<std::int64_t>(maker.capacity) : 0;
    return std::max<std::int64_t>(0, Count(maker.id, good) - own);
}

std::int64_t TradeRules::StorageOf(const Room& maker) const {
    const std::int64_t places = state_.settings.goods.makerStoragePlaces;
    return state_.settings.goods.makerStorage * std::max<std::int64_t>(1, (static_cast<std::int64_t>(maker.capacity) + places - 1) / places);
}

std::int64_t TradeRules::StorageUsed(const Room& maker) {
    std::int64_t used = 0;
    for (const std::uint32_t at : At(maker.id)) {
        used += SpaceOf(state_.items[at].kind) * state_.items[at].count;
    }
    if (const std::optional<ItemKind> tool = ToolOf(maker)) {
        used -= SpaceOf(*tool) * (Count(maker.id, {*tool}) - Spare(maker, {*tool}));
    }
    return used;
}

void TradeRules::Finish(const Room& maker, Batch& batch, std::uint8_t level) {
    const Quality quality = QualityBy(level, ((state_.tick / kMinutesPerHour) + (maker.id.value * 37) + static_cast<std::uint64_t>(batch.madeToday)) % 100);
    const bool stacks = RulesOf(batch.kind).stacks;
    for (std::int64_t left = batch.units; left > 0; left -= stacks ? left : 1) {
        Put({.kind = batch.kind,
             .material = RulesOf(batch.kind).materials[0],
             .quality = quality,
             .count = stacks ? static_cast<std::uint32_t>(left) : 1U,
             .owner = maker.owner,
             .place = ItemPlace::Room,
             .where = maker.id,
             .maker = maker.id,
             .madeAt = state_.tick,
             .design = batch.design});
    }
    Today(batch.kind).made += batch.units;
    batch.madeToday += batch.units;
    batch.units = 0;
}

void TradeRules::MakeGoods() {
    struct Crew {
        const Room* room{};
        std::int64_t minutes{};
        std::uint8_t level{};
    };
    // By room id: an hour begun on shift counts whole.
    std::map<std::uint64_t, Crew> crews;
    for (const Robot& robot : state_.robots) {
        if (robot.activity != RobotActivity::Working || state_.tick <= robot.shiftStartsAt ||
            robot.location != robot.workspace) {
            continue;
        }
        if (const auto job = world_.rooms_.Find(robot.workspace); job && MakesGoods(*job->room)) {
            Crew& crew = crews[robot.workspace.value];
            crew.room = job->room;
            crew.minutes += kMinutesPerHour;
            crew.level = std::max(crew.level, robot.jobLevel);
        }
    }
    if (crews.empty()) {
        return;
    }
    std::vector<Supply> supplies = Supplies();
    std::vector<Batch>& batches = state_.trade.batches;
    for (const auto& [id, crew] : crews) {
        auto batch = std::ranges::lower_bound(batches, EntityId{id}, {}, &Batch::room);
        if (batch == batches.end() || batch->room != EntityId{id}) {
            batch = batches.insert(batch, Batch{.room = EntityId{id}});
        }
        std::int64_t minutes = crew.minutes;
        while (minutes > 0) {
            if (batch->units == 0) {
                // What the city has the least of against what it wants.
                const auto scarcest = std::ranges::min_element(supplies, [](const Supply& a, const Supply& b) {
                    return a.have * b.target < b.have * a.target;
                });
                const std::int64_t used = StorageUsed(*crew.room);
                if (scarcest == supplies.end()) {
                    break;
                }
                const std::int64_t units = BatchOf(state_.settings, scarcest->good.kind);
                if (used > 0 && used + (units * SpaceOf(scarcest->good.kind)) > StorageOf(*crew.room)) {
                    break;  // Full: the rest of the hour is idle.
                }
                batch->kind = scarcest->good.kind;
                batch->design = scarcest->good.design;
                batch->units = units;
                batch->minutesDone = 0;
                scarcest->have += units;
            }
            const std::int64_t work = std::min(minutes, WorkOf(state_.settings, *batch) - batch->minutesDone);
            batch->minutesDone += std::max<std::int64_t>(0, work);
            minutes -= std::max<std::int64_t>(0, work);
            if (batch->minutesDone >= WorkOf(state_.settings, *batch)) {
                Finish(*crew.room, *batch, crew.level);
            }
        }
    }
}

}  // namespace mechapunk::sim
