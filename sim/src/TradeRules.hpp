#pragma once

// The rules of goods: how items are used, sold, worn out and replaced. Made
// where it is needed from the world it works on; it holds nothing itself, the
// state is `WorldState::items` and `WorldState::trade`.
// REQ-322

#include <cstdint>
#include <map>
#include <optional>
#include <string_view>
#include <utility>
#include <vector>

#include "mechapunk/sim/Body.hpp"
#include "mechapunk/sim/Trade.hpp"
#include "mechapunk/sim/World.hpp"

namespace mechapunk::sim {

// What is stocked, made and sold: a kind, and for a body part which one (its
// name in the wardrobe's table).
struct Good {
    ItemKind kind{};
    std::string_view design{};

    bool operator==(const Good&) const = default;
};

struct GoodTarget {
    Good good;
    std::int64_t count{};
};

// What a room that is no home should hold, in a fixed order (TradeStock.cpp).
[[nodiscard]] std::vector<GoodTarget> TargetsOf(const ItemSettings& settings, const Room& room);
// What a home should hold for its sleepers.
[[nodiscard]] std::vector<GoodTarget> HomeTargetsOf(const ItemSettings& settings, const Room& home);
// The highest price whose fee at customs can be paid too with this much money.
[[nodiscard]] std::int64_t PriceWithin(std::int64_t money, std::int64_t percent);
// The tool of the work done in a room, if it needs one.
[[nodiscard]] std::optional<ItemKind> ToolOf(const Room& room);

class TradeRules {
public:
    explicit TradeRules(World& world) : world_(world), state_(world.state_) {}

    // Stock, in TradeStock.cpp.
    // The items at a place: a room, or a robot that holds or wears them.
    [[nodiscard]] const std::vector<std::uint32_t>& At(EntityId where);
    // Units lying in a room or held by a robot; what is worn does not count.
    [[nodiscard]] std::int64_t Count(EntityId where, const Good& good);
    // Adds an item to its place, to a stack of its like if there is one.
    void Put(Item item);
    // Takes one unit out of a place.
    [[nodiscard]] std::optional<Item> TakeOne(EntityId where, const Good& good);
    // One use of the first item of a kind at a place; it may break. Whether
    // there was one.
    bool WearOne(EntityId where, ItemKind kind);
    // Counts what was added behind the rules' back from this position on: a
    // newcomer's things.
    void CountBrought(std::size_t from);
    // A robot is gone: its hands and legs go to a black market, the rest of
    // what it wore and held with it.
    void Salvage(const Robot& robot);
    // A new city's first stock: fills every room but the homes up to its
    // targets, out of nothing.
    void Restock();
    // After midnight's changes: goods of closed rooms, belongings of robots that
    // moved, and the day's books.
    void Night();
    // The stock as it is becomes the start of the day.
    void StartBooks();

    // Use, in TradeUse.cpp.
    // Whether a place has what it serves; true for those that serve nothing.
    [[nodiscard]] bool CanServe(const Room& venue);
    // A guest comes in: a drink or a meal. False when there was none.
    bool Serve(const Room& venue);
    // What a robot's home lacks, 0 to 100: how badly it needs a shop.
    [[nodiscard]] std::int64_t HomeWant(const Robot& robot);
    // Fills a bag at a shop with what the home lacks, within the robot's
    // means; the price of it, and whether the shelves had anything it wanted.
    struct Basket {
        std::int64_t price{};
        bool served{true};
    };
    [[nodiscard]] Basket FillBag(Robot& robot, const Room& shop);
    // Home again: the bag is unpacked and what is needed is used.
    void ComeHome(Robot& robot);
    // A shift is over: the workplace's tool has worn.
    void WearTool(const Robot& robot);

    // Goods from abroad, in TradeCustoms.cpp.
    // REQ-323
    // A new city's customs has what a day's trains bring.
    void OpenCustoms();
    // A train comes to a stand at this minute: customs' shelf is filled up.
    void TrainAtCustoms();
    // The owners order what their rooms lack, as far as their money goes: from
    // the city's makers, and what those have not, if `abroad`, at customs.
    void Order(bool abroad);
    // One of an owner's goods was sold, served or broken: what a new one costs
    // at customs is kept for it, in place of as much for supplies.
    void SetAside(EntityId owner, const Good& good);
    // Before the robots act: a train at customs, and on every hour the makers'
    // work and the owners' orders; abroad only while customs is open with a
    // clerk at the counter.
    void Minute();
    // How badly a robot needs what no shop has, customs has and it can pay: 0
    // to 100; 0 always when customs is closed.
    [[nodiscard]] std::int64_t CustomsWant(const Robot& robot);
    // Buys that for its home; the price is everything it paid.
    [[nodiscard]] Basket BuyAbroad(Robot& robot, const Room& customs);

    // What the city makes, in TradeMaking.cpp.
    // REQ-324
    // An hour of work of everyone on shift at a maker goes into its batch.
    void MakeGoods();
    // What the city's rooms want of a good that can be made, and what they and
    // the makers have or are making.
    struct Supply {
        Good good;
        std::int64_t target{};
        std::int64_t have{};
    };
    [[nodiscard]] std::vector<Supply> Supplies();
    // What a maker has of a good to sell: all but its own tools.
    [[nodiscard]] std::int64_t Spare(const Room& maker, const Good& good);
    // The room its goods take, of `goods.makerStorage`.
    [[nodiscard]] std::int64_t StorageUsed(const Room& maker);

    // What buyers owe makers: by the owners' ids, buyer first.
    using Sales = std::map<std::pair<std::uint64_t, std::uint64_t>, std::int64_t>;
    // Brings a room what makers have of what it wants, for `money` at most;
    // what it costs.
    std::int64_t BuyMade(const Room& buyer, const GoodTarget& wanted, const std::vector<const Room*>& makers, std::int64_t money,
                         Sales& sales);

    // Parts, in TradeParts.cpp.
    // Whether a clinic or black market has this part for this robot.
    [[nodiscard]] bool HasPart(const Room& venue, const Robot& robot, BodyPart part);
    // Fits it in place of the old one; its condition, or nothing without one.
    std::optional<std::int32_t> FitPart(const Room& venue, const Robot& robot, BodyPart part);

private:
    [[nodiscard]] GoodsCount& Today(ItemKind kind) { return state_.trade.today.Of(kind); }
    [[nodiscard]] Item* First(EntityId where, const Good& good);
    // Out of the city: count 0 and nowhere, until midnight sweeps it out.
    void Remove(Item& item);
    void Move(Item& item, ItemPlace place, EntityId where, EntityId owner);
    // New goods for a room: `count` of them, or one if they do not stack.
    [[nodiscard]] Item NewGoods(const Good& good, std::int64_t count) const;
    // What customs could sell of a kind, and that much less of it. A city with
    // no City Hall buys abroad without a shelf.
    [[nodiscard]] std::int64_t OnShelf(ItemKind kind) const;
    void OffShelf(ItemKind kind, std::int64_t count);
    // What one of a kind costs at customs, fee included.
    [[nodiscard]] std::int64_t CostOf(ItemKind kind) const;
    [[nodiscard]] bool ClerkAt(const Room& customs) const;
    [[nodiscard]] bool InShops(const Good& good);
    // What a robot may spend at customs: its pocket and savings, but for the
    // rent and the fare home, within the day's budget.
    [[nodiscard]] std::int64_t MeansAbroad(const Robot& robot) const;
    void Finish(const Room& maker, Batch& batch, std::uint8_t level);
    // The makers that have something, the one that sells first in front.
    [[nodiscard]] std::vector<const Room*> Makers();
    void PayMakers(const Sales& sales);
    // City Hall gets price and fee from a buyer; what it keeps is the fee.
    void PayCustoms(EntityId buyer, std::int64_t price);
    // The price of goods leaves the city.
    void PayAbroad(std::int64_t price);
    [[nodiscard]] Good PartFor(const Robot& robot, BodyPart part);
    [[nodiscard]] std::int64_t Lacking(const Robot& robot, const GoodTarget& target);
    [[nodiscard]] std::vector<GoodTarget> Missing(const Robot& robot);

    World& world_;
    WorldState& state_;
};

}  // namespace mechapunk::sim
