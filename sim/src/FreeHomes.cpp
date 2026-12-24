#include "FreeHomes.hpp"

#include <algorithm>
#include <functional>
#include <limits>
#include <utility>

namespace mechapunk::sim {

namespace {

// How the lists are sorted.
auto DearerFirst(const std::vector<HomeOffer>& homes) {
    return [&homes](std::uint32_t a, std::uint32_t b) {
        return homes[a].rent != homes[b].rent ? homes[a].rent > homes[b].rent : a < b;
    };
}

}  // namespace

std::int64_t MostRent(std::int64_t money, std::int64_t nights) noexcept {
    if (money < 0) {
        return -1;
    }
    return nights > 0 ? money / nights : std::numeric_limits<std::int64_t>::max();
}

// REQ-274
FreeHomes::FreeHomes(std::vector<HomeOffer> homes) : homes_(std::move(homes)) {
    for (std::uint32_t place = 0; place != homes_.size(); ++place) {
        const HomeOffer& home = homes_[place];
        placeOf_.emplace(home.room.value, place);
        if (home.free) {
            (home.dorm ? dorms_ : market_).push_back(place);
        }
    }
    std::ranges::sort(market_, DearerFirst(homes_));
    std::ranges::sort(dorms_, DearerFirst(homes_));
}

std::optional<EntityId> FreeHomes::Cheapest() const {
    const auto rentAt = [this](std::uint32_t place) { return homes_[place].rent; };
    std::optional<std::uint32_t> best;
    for (const auto* list : {&market_, &dorms_}) {
        if (list->empty()) {
            continue;
        }
        // The first in the city's order of those at the lowest rent, the last.
        const std::uint32_t first =
            *std::ranges::lower_bound(*list, rentAt(list->back()), std::greater{}, rentAt);
        if (!best || rentAt(first) < rentAt(*best) ||
            (rentAt(first) == rentAt(*best) && first < *best)) {
            best = first;
        }
    }
    return best ? std::optional{homes_[*best].room} : std::nullopt;
}

std::optional<EntityId> FreeHomes::Dearest(std::int64_t above, std::int64_t most) const {
    const auto found =
        std::ranges::lower_bound(market_, most, std::greater{},
                                 [this](std::uint32_t place) { return homes_[place].rent; });
    if (found == market_.end() || homes_[*found].rent <= above) {
        return std::nullopt;
    }
    return homes_[*found].room;
}

std::optional<EntityId> FreeHomes::DearestToShare(std::int64_t mostEach) const {
    const auto found = std::ranges::find_if(market_, [&](std::uint32_t place) {
        const HomeOffer& home = homes_[place];
        return home.sleeps >= 2 && (home.rent + home.sleeps - 1) / home.sleeps <= mostEach;
    });
    return found != market_.end() ? std::optional{homes_[*found].room} : std::nullopt;
}

void FreeHomes::Take(EntityId room) { Move(room, false); }

void FreeHomes::GiveBack(EntityId room) { Move(room, true); }

void FreeHomes::Move(EntityId room, bool free) {
    const auto found = placeOf_.find(room.value);
    if (found == placeOf_.end() || homes_[found->second].free == free) {
        return;
    }
    HomeOffer& home = homes_[found->second];
    home.free = free;
    std::vector<std::uint32_t>& list = home.dorm ? dorms_ : market_;
    const auto at = std::ranges::lower_bound(list, found->second, DearerFirst(homes_));
    if (free) {
        list.insert(at, found->second);
    } else {
        list.erase(at);
    }
}

}  // namespace mechapunk::sim
