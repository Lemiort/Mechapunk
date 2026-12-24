// The homes nobody lives in, for one night's review of homes: found by what a
// robot can pay instead of going through every apartment of the city for each.
#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <unordered_map>
#include <vector>

#include "mechapunk/sim/Ids.hpp"

namespace mechapunk::sim {

// A home a robot may move into once nobody lives there.
struct HomeOffer {
    EntityId room;
    std::int64_t rent{};      // Tonight's; it must not change during the review.
    std::uint32_t sleeps{1};  // The room's capacity.
    bool dorm{false};
    bool free{true};
};

// The most rent a robot with `money` can pay for `nights` nights; negative
// when it can pay none.
[[nodiscard]] std::int64_t MostRent(std::int64_t money, std::int64_t nights) noexcept;

// REQ-274
class FreeHomes {
public:
    // Every home of the city, in the city's order, but those in buildings going
    // up. Of homes at the same rent the first in that order is always taken.
    explicit FreeHomes(std::vector<HomeOffer> homes);

    // The cheapest home there is, dorms included.
    [[nodiscard]] std::optional<EntityId> Cheapest() const;
    // The dearest home on the market - no dorm - for more than `above` and at
    // most `most`.
    [[nodiscard]] std::optional<EntityId> Dearest(std::int64_t above, std::int64_t most) const;
    // The dearest on the market that sleeps two or more, when everyone it
    // sleeps pays an equal share of at most `mostEach`.
    [[nodiscard]] std::optional<EntityId> DearestToShare(std::int64_t mostEach) const;

    // Somebody moves in; the last one moves out. A room that was not among the
    // homes stays off the lists.
    void Take(EntityId room);
    void GiveBack(EntityId room);

private:
    void Move(EntityId room, bool free);

    std::vector<HomeOffer> homes_;
    std::unordered_map<std::uint64_t, std::uint32_t> placeOf_;  // In homes_.
    // Places in homes_ of the free ones: dearest first, then the city's order.
    std::vector<std::uint32_t> market_;
    std::vector<std::uint32_t> dorms_;
};

}  // namespace mechapunk::sim
