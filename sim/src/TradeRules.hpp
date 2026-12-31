#pragma once

// The rules of goods: how items are used, sold, worn out and replaced. Made
// where it is needed from the world it works on; it holds nothing itself, the
// state is `WorldState::items` and `WorldState::trade`.
// REQ-322

#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

#include "mechapunk/sim/Body.hpp"
#include "mechapunk/sim/Trade.hpp"
#include "mechapunk/sim/Warehouses.hpp"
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
    // What the train takes, sold abroad.
    void Export();
    // One of an owner's goods was sold, served or broken: what a new one costs
    // at customs is kept for it, in place of as much for supplies.
    void SetAside(EntityId owner, const Good& good);
    // Before the robots act: a train at customs, and on every hour the makers'
    // work, the owners' orders and the surplus for export; abroad only while
    // customs is open with a clerk at the counter.
    void Minute();
    // Units of space one train takes abroad (REQ-326).
    [[nodiscard]] std::int64_t TrainTakes() const;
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
    // What rooms want and have by kind, for the statistics. REQ-327
    void CountWants();
    // What a maker has of a good to sell: all but its own tools.
    [[nodiscard]] std::int64_t Spare(const Room& maker, const Good& good);
    // How much room it has for goods: `goods.makerStorage` for every `goods.makerStoragePlaces` places.
    [[nodiscard]] std::int64_t StorageOf(const Room& maker) const;
    // The room its goods take of that.
    [[nodiscard]] std::int64_t StorageUsed(const Room& maker);

    // Orders and deliveries, in TradeOrders.cpp and TradeWarehouses.cpp.
    // REQ-325
    // The owners order what their rooms lack, the emptiest room first, as far
    // as their money goes: from the nearest warehouse that has it, else the
    // nearest maker, else, if `abroad`, at customs.
    void Order(bool abroad);
    // Makers with a full storage and warehouses with too much send a load to
    // customs, for the next trains (REQ-326).
    void OrderExports();
    // What a warehouse should have, by the city's use.
    [[nodiscard]] std::vector<GoodTarget> WarehouseTargets(const Room& warehouse);
    // The business of the warehouses, in TradeWarehouseFirms.cpp.
    // REQ-330
    // Midnight, before the city builds: closes their books, picks one to close
    // and counts the nights on which another would pay.
    void ReviewWarehouses();
    // The warehouse that would earn most from what the city buys past those it
    // has, if one would pay.
    [[nodiscard]] std::optional<WarehousePlan> WarehouseWanted() const;
    // The company of industry with the most money to spare, if that buys the
    // first goods.
    [[nodiscard]] EntityId WarehouseOwner(std::int64_t stock) const;
    // Midnight: orders of closed rooms lapse, those of sold ones change hands,
    // the couriers' fee follows their costs.
    void ReviewDeliveries();

    // The courier's shift, in TradeCouriers.cpp.
    // REQ-325
    // A courier on the clock acts: loads, unloads, takes the next delivery or
    // goes back to its depot. False when it is none, or its shift is over and
    // its hands are empty.
    bool Courier(Robot& robot);
    // Whether its job is at a depot.
    [[nodiscard]] bool IsCourier(const Robot& robot) const;
    // A courier is gone: what it carried is back where it came from.
    void DropLoad(const Robot& robot);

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
    // What a warehouse or maker can sell of a good: new, not its own tool and
    // promised to nobody.
    struct Offer {
        const Room* room{};
        std::int64_t* hands{};  // Units of space a warehouse can still send today.
        bool warehouse{};
        std::int64_t spare{};
        std::int64_t price{};  // Of one.
        Quality quality{};
    };
    // Goods that wait for a courier: where, what and how good.
    using Waiting = std::map<std::tuple<std::uint64_t, ItemKind, std::string, Quality>, std::int64_t>;
    [[nodiscard]] Waiting WaitingGoods() const;
    using GoodKey = std::pair<ItemKind, std::string>;
    using Offers = std::map<GoodKey, std::vector<Offer>>;
    // With `hands` a warehouse sells only as much as its staff can send out.
    using Hands = std::map<std::uint64_t, std::int64_t>;
    [[nodiscard]] Offers OffersNow(Hands* hands = nullptr);
    // What the staff of each warehouse can still send out today, by building.
    [[nodiscard]] Hands WarehouseHands() const;
    // Its building makes way for another workplace.
    void PullDown(const Building& building);
    // The nearest of them for a room with this much money, the cheapest there;
    // none when nobody has any it can pay for.
    [[nodiscard]] Offer* Nearest(std::vector<Offer>& offers, const Room& buyer, bool fromWarehouses, std::int64_t money);
    // Metres along the streets between the doors of two rooms' buildings.
    [[nodiscard]] std::int64_t MetersBetween(EntityId from, EntityId to) const;
    Delivery& AddDelivery(const Good& good, std::int64_t count, EntityId from, EntityId to);
    // What an owner has promised to pay for what is on its way.
    [[nodiscard]] std::map<std::uint64_t, std::int64_t> Promised() const;
    // The goods came: they stand for its supplies (REQ-323).
    void BookGoods(Organization& buyer, std::int64_t paid, std::int64_t replaced);
    // Moves the goods of a delivery, its seller's, to another place and owner;
    // how many there were.
    std::int64_t Shift(EntityId from, const Delivery& delivery, ItemPlace place, EntityId where, EntityId to);
    bool Load(Robot& robot, Delivery& delivery);
    // Whether the delivery is done; false: it goes back.
    bool Unload(Robot& robot, Delivery& delivery);
    void WriteOffLoad(const Robot& robot, const Delivery& delivery);
    // The first delivery it can bring before its shift is over, with whatever
    // else goes the same way; where to fetch it.
    [[nodiscard]] EntityId TakeNext(Robot& robot, Tick shiftEnd);
    // Goods whose room closed go to another place of their owner, else to a
    // warehouse with room.
    [[nodiscard]] const Room* PlaceFor(const Item& item);
    // City Hall gets price and fee from a buyer; what it keeps is the fee.
    void PayCustoms(EntityId buyer, std::int64_t price);
    // The price of goods leaves the city.
    void PayAbroad(std::int64_t price);
    [[nodiscard]] const Room* CustomsRoom() const;
    [[nodiscard]] Good PartFor(const Robot& robot, BodyPart part);
    [[nodiscard]] std::int64_t Lacking(const Robot& robot, const GoodTarget& target);
    [[nodiscard]] std::vector<GoodTarget> Missing(const Robot& robot);

    World& world_;
    WorldState& state_;
};

}  // namespace mechapunk::sim
