// The city's stock: what each room should hold, adding and taking items, and
// the nightly books (specs/012-goods-and-customs/, research.md R5 and R9).

#include <algorithm>
#include <cstdint>
#include <iterator>
#include <optional>
#include <utility>
#include <vector>

#include "TradeRules.hpp"
#include "mechapunk/sim/Venues.hpp"
#include "mechapunk/sim/Wardrobe.hpp"
#include "mechapunk/sim/architect/RoomUnits.hpp"

namespace mechapunk::sim {
namespace {

bool Same(const Item& item, const Good& good) {
    return item.count > 0 && item.kind == good.kind && item.design == good.design &&
           (item.place == ItemPlace::Room || item.place == ItemPlace::Held);
}

// Goods a closed shop or a building that is gone leaves behind have no place.
bool KeepsGoods(RoomKind kind) { return kind != RoomKind::VacantStore; }

}  // namespace

StockCounts CountStock(const WorldState& state) {
    StockCounts counts{};
    for (const Item& item : state.items) {
        counts.at(static_cast<std::size_t>(item.kind)) += item.count;
    }
    return counts;
}

// The industry of a workspace is its name, which starts with its type's
// `workspace`: the foundry's Smelting Bay keeps welders, the assembly line's
// Assembly Cell and the repair shop's Service Bay wrenches, the data farm's
// Server Hall scanners.
std::optional<ItemKind> ToolOf(const Room& room) {
    switch (room.kind) {
        case RoomKind::Ward:
        case RoomKind::Clinic: return ItemKind::Scanner;
        case RoomKind::SiteOffice: return ItemKind::Wrench;
        case RoomKind::PoliceStation: return ItemKind::Baton;
        case RoomKind::Workspace:
            if (room.name.starts_with("Smelting Bay")) {
                return ItemKind::Welder;
            }
            if (room.name.starts_with("Assembly Cell") || room.name.starts_with("Service Bay")) {
                return ItemKind::Wrench;
            }
            if (room.name.starts_with("Server Hall")) {
                return ItemKind::Scanner;
            }
            return std::nullopt;
        default: return std::nullopt;
    }
}

// A corporation's offices and a factory's.
bool IsOffice(const Room& room) {
    return room.kind == RoomKind::Workspace && (room.name.starts_with("Office Floor") || room.name.starts_with("Works Office"));
}

std::vector<GoodTarget> TargetsOf(const ItemSettings& settings, const Room& room, std::int64_t shelves) {
    const auto seats = static_cast<std::int64_t>(room.capacity);
    std::vector<GoodTarget> targets;
    if (room.kind == RoomKind::Bar) {
        targets = {{{ItemKind::Cup}, settings.cupsPerSeat * seats}, {{ItemKind::Bottle}, settings.bottlesPerSeat * seats}};
    } else if (room.kind == RoomKind::Diner) {
        targets = {{{ItemKind::Plate}, settings.platesPerSeat * seats}, {{ItemKind::Meal}, settings.mealsPerSeat * seats}};
    } else if (room.kind == RoomKind::Shop) {
        for (const ItemKind kind : {ItemKind::Snack, ItemKind::Coolant, ItemKind::Plate, ItemKind::Cup, ItemKind::Battery}) {
            // Batteries are dear and last: a tenth of the rest.
            const std::int64_t least = kind == ItemKind::Battery ? (settings.shopGoods + 9) / 10 : settings.shopGoods;
            targets.push_back({{kind}, least * std::max(shelves, kShelvesPerStock) / kShelvesPerStock, least});
        }
    }
    // For each place what a home has for a sleeper; nobody needs it enough to
    // buy it abroad. REQ-339
    if (IsOffice(room)) {
        targets = {{{ItemKind::Snack}, settings.homeSnacks * seats, 0},
                   {{ItemKind::Coolant}, settings.homeCoolant * seats, 0},
                   {{ItemKind::Cup}, settings.homeCups * seats, 0}};
    }
    // One tool a shift seat.
    if (const std::optional<ItemKind> tool = ToolOf(room)) {
        targets.push_back({{*tool}, room.kind == RoomKind::Ward ? static_cast<std::int64_t>(StaffPerShift(room)) : seats});
    }
    if (room.kind == RoomKind::Ward || room.kind == RoomKind::Clinic) {
        // The parts a robot can get new, in every style.
        const std::int64_t each = room.kind == RoomKind::Ward ? settings.partsPerWard : settings.partsPerClinic;
        for (const Design& design : Designs()) {
            if (design.slot == WardrobeSlot::Torso || design.slot == WardrobeSlot::LeftHand ||
                design.slot == WardrobeSlot::RightHand || design.slot == WardrobeSlot::Legs) {
                targets.push_back({{ItemKind::BodyPart, design.name}, each});
            }
        }
    }
    return targets;
}

std::vector<GoodTarget> HomeTargetsOf(const ItemSettings& settings, const Room& home) {
    const auto sleepers = static_cast<std::int64_t>(Sleeps(home.apartmentClass));
    return {{{ItemKind::Plate}, settings.homePlates * sleepers},
            {{ItemKind::Cup}, settings.homeCups * sleepers},
            {{ItemKind::Snack}, settings.homeSnacks * sleepers},
            {{ItemKind::Coolant}, settings.homeCoolant * sleepers},
            {{ItemKind::Battery}, settings.homeBatteries * sleepers}};
}

// REQ-335
std::vector<GoodTarget> TradeRules::TargetsIn(const Building& building, const Room& room) {
    if (IsWarehouse(room)) {
        return WarehouseTargets(room);
    }
    if (room.kind != RoomKind::Shop) {
        return TargetsOf(state_.settings.items, room);
    }
    const auto& shops = ShelvesIn(building);
    const auto found = std::ranges::find(shops, room.id, [](const auto& each) { return each.first; });
    return TargetsOf(state_.settings.items, room, found != shops.end() ? found->second : 0);
}

const std::vector<std::pair<EntityId, std::int64_t>>& TradeRules::ShelvesIn(const Building& building) {
    // All the plan and its trades are read from.
    std::uint64_t read = 14695981039346656037ULL;
    const auto add = [&read](std::uint64_t value) { read = (read ^ value) * 1099511628211ULL; };
    add(static_cast<std::uint64_t>(building.style));
    add(building.floors);
    add(building.floorDemand.size());
    for (const Room& each : building.rooms) {
        if (each.kind != RoomKind::Apartment) {
            add(each.id.value);
            add(static_cast<std::uint64_t>(each.kind));
            add((static_cast<std::uint64_t>(each.floor) << 32U) | each.unit);
        }
    }
    StockIndex::Shelves& known = world_.stock_.shelves[building.id.value];
    if (known.shops.empty() || known.read != read) {
        known = {.read = read, .shops = ShopShelvesOf(building)};
    }
    return known.shops;
}

void TradeRules::ReadShelves() {
    for (const Building& building : state_.city.buildings) {
        if (std::ranges::contains(building.rooms, RoomKind::Shop, &Room::kind)) {
            ShelvesIn(building);
        }
    }
}

const std::vector<std::uint32_t>& TradeRules::At(EntityId where) {
    static const std::vector<std::uint32_t> kNone;
    StockIndex& index = world_.stock_;
    const EntityId last = state_.items.empty() ? EntityId{} : state_.items.back().id;
    if (index.size != state_.items.size() || index.last != last) {
        index.places.clear();
        for (std::size_t at = 0; at != state_.items.size(); ++at) {
            if (state_.items[at].count > 0) {
                index.places[state_.items[at].where.value].push_back(static_cast<std::uint32_t>(at));
            }
        }
        index.size = state_.items.size();
        index.last = last;
    }
    const auto found = index.places.find(where.value);
    return found != index.places.end() ? found->second : kNone;
}

Item* TradeRules::First(EntityId where, const Good& good) {
    for (const std::uint32_t at : At(where)) {
        if (Same(state_.items[at], good)) {
            return &state_.items[at];
        }
    }
    return nullptr;
}

std::int64_t TradeRules::Count(EntityId where, const Good& good) {
    std::int64_t count = 0;
    for (const std::uint32_t at : At(where)) {
        if (Same(state_.items[at], good)) {
            count += state_.items[at].count;
        }
    }
    return count;
}

void TradeRules::Put(Item item) {
    if (item.count == 0) {
        return;
    }
    const std::vector<std::uint32_t>& there = At(item.where);  // The index is whole from here on.
    if (RulesOf(item.kind).stacks) {
        for (const std::uint32_t at : there) {
            Item& stack = state_.items[at];
            if (stack.kind == item.kind && stack.material == item.material && stack.quality == item.quality &&
                stack.owner == item.owner && stack.place == item.place) {
                stack.count += item.count;
                stack.maker = item.maker;  // The last one's. REQ-324
                stack.madeAt = item.madeAt;
                return;
            }
        }
    }
    item.id = state_.itemIds.Allocate();
    StockIndex& index = world_.stock_;
    index.places[item.where.value].push_back(static_cast<std::uint32_t>(state_.items.size()));
    index.last = item.id;
    state_.items.push_back(std::move(item));
    index.size = state_.items.size();
}

void TradeRules::Remove(Item& item) {
    const auto position = static_cast<std::uint32_t>(&item - state_.items.data());
    static_cast<void>(At(item.where));
    std::erase(world_.stock_.places[item.where.value], position);
    item.count = 0;
    item.place = ItemPlace::Room;
    item.where = {};
}

void TradeRules::Move(Item& item, ItemPlace place, EntityId where, EntityId owner) {
    const auto position = static_cast<std::uint32_t>(&item - state_.items.data());
    static_cast<void>(At(item.where));
    std::erase(world_.stock_.places[item.where.value], position);
    item.place = place;
    item.where = where;
    item.owner = owner;
    std::vector<std::uint32_t>& there = world_.stock_.places[where.value];
    there.insert(std::ranges::lower_bound(there, position), position);
}

std::optional<Item> TradeRules::TakeOne(EntityId where, const Good& good) {
    Item* found = First(where, good);
    if (found == nullptr) {
        return std::nullopt;
    }
    Item one = *found;
    one.count = 1;
    if (found->count > 1) {
        // The one in use stays; a whole one goes.
        one.condition = 1000;
        one.charge = 0;
        --found->count;
    } else {
        Remove(*found);
    }
    return one;
}

bool TradeRules::WearOne(EntityId where, ItemKind kind) {
    Item* item = First(where, {kind});
    if (item == nullptr) {
        return false;
    }
    item->condition -= WearOf(*item);
    if (item->condition <= 0) {
        ++Today(kind).broken;
        // At home the residents buy the next one, not the landlord.
        if (const auto room = world_.rooms_.Find(where); room && room->room->kind != RoomKind::Apartment) {
            SetAside(room->room->owner, {kind});
        }
        if (item->count > 1) {
            --item->count;
            item->condition = 1000;
        } else {
            Remove(*item);
        }
    }
    return true;
}

void TradeRules::CountBrought(std::size_t from) {
    // The index grows with them: a train brings many robots in one minute.
    StockIndex& index = world_.stock_;
    const bool whole = from > 0 && index.size == from && index.last == state_.items[from - 1].id;
    for (std::size_t at = from; at < state_.items.size(); ++at) {
        const Item& item = state_.items[at];
        Today(item.kind).brought += item.count;
        if (whole) {
            index.places[item.where.value].push_back(static_cast<std::uint32_t>(at));
            index.size = at + 1;
            index.last = item.id;
        }
    }
}

void TradeRules::StartBooks() { state_.trade.stock = CountStock(state_); }

Item TradeRules::NewGoods(const Good& good, std::int64_t count) const {
    const ItemRules& rules = RulesOf(good.kind);
    Item item{.kind = good.kind,
              .material = rules.materials[0],
              .count = rules.stacks ? static_cast<std::uint32_t>(count) : 1U,
              .place = ItemPlace::Room,
              .design = std::string{good.design}};
    // Every so many single things are finer, by the number of things there
    // are: no draw.
    if (!rules.stacks && state_.items.size() % static_cast<std::size_t>(state_.settings.items.fineEvery) == 0) {
        item.quality = Quality::Fine;
    }
    return item;
}

void TradeRules::Restock() {
    for (const Building& building : state_.city.buildings) {
        for (const Room& room : building.rooms) {
            if (IsWarehouse(room)) {
                continue;  // It buys its own.
            }
            for (const GoodTarget& target : TargetsIn(building, room)) {
                std::int64_t missing = target.count - Count(room.id, target.good);
                while (missing > 0) {
                    Item item = NewGoods(target.good, missing);
                    item.owner = room.owner;
                    item.where = room.id;
                    missing -= item.count;
                    Put(std::move(item));
                }
            }
        }
    }
}

void TradeRules::Night() {
    std::unordered_map<std::uint64_t, const Room*> rooms;
    for (const Building& building : state_.city.buildings) {
        for (const Room& room : building.rooms) {
            rooms.emplace(room.id.value, &room);
        }
    }
    // By position: `Move` and `Remove` add nothing to the list.
    for (Item& item : state_.items) {
        if (item.count == 0 || item.place != ItemPlace::Room) {
            continue;
        }
        const auto found = rooms.find(item.where.value);
        if (found == rooms.end() || !KeepsGoods(found->second->kind)) {
            // Its owner has another use for it, or a warehouse takes it.
            // REQ-325
            if (const Room* place = PlaceFor(item)) {
                // A warehouse sells what is new: the one in use is thrown away.
                if (IsWarehouse(*place) && item.condition != 1000) {
                    ++Today(item.kind).writtenOff;
                    if (item.count == 1) {
                        Remove(item);
                        continue;
                    }
                    --item.count;
                    item.condition = 1000;
                    item.charge = 0;
                }
                Move(item, ItemPlace::Room, place->id, place->owner);
                continue;
            }
            Today(item.kind).writtenOff += item.count;
            Remove(item);
            continue;
        }
        const Room& room = *found->second;
        if (item.owner == room.owner || room.kind == RoomKind::Customs) {
            continue;  // At customs lies what others bought or sell.
        }
        // A robot's things follow it to its new home. What is left of a robot
        // that is gone, and of a business that sold, is the owner's of the room.
        const Robot* owner = room.kind == RoomKind::Apartment ? world_.FindRobot(item.owner) : nullptr;
        if (owner == nullptr) {
            item.owner = room.owner;
        } else if (owner->apartment != room.id && owner->apartment.IsValid()) {
            Move(item, ItemPlace::Room, owner->apartment, owner->id);
        }
    }
    std::erase_if(state_.items, [](const Item& item) { return item.count == 0; });
    ReviewDeliveries();  // REQ-325
    // REQ-324
    std::erase_if(state_.trade.batches, [&](const Batch& batch) {
        const auto found = rooms.find(batch.room.value);
        return found == rooms.end() || !MakesGoods(*found->second);
    });
    for (Batch& batch : state_.trade.batches) {
        batch.madeToday = 0;
    }
    // Goods stand for the supplies of the day they were paid on, no longer.
    // REQ-323
    for (Organization& each : state_.economy.organizations) {
        each.goodsPaid = 0;
    }
    state_.trade.yesterday = std::exchange(state_.trade.today, {});
    StartBooks();
    CountWants();
    // REQ-327
    if (!state_.history.empty() && state_.history.back().day == DayNumber(state_.tick - 1)) {
        state_.history.back().goods = DayOf(state_.trade.yesterday, state_.trade.stock);
    }
}

}  // namespace mechapunk::sim
