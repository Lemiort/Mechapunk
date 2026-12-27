#include <gtest/gtest.h>

#include <cstdint>
#include <set>
#include <string_view>
#include <vector>

#include "mechapunk/sim/City.hpp"
#include "mechapunk/sim/Items.hpp"
#include "mechapunk/sim/Random.hpp"
#include "mechapunk/sim/Save.hpp"
#include "mechapunk/sim/World.hpp"

namespace sim = mechapunk::sim;

namespace {

sim::EntityId Id(std::uint64_t value) { return sim::EntityId{value}; }

sim::Item MakeItem(sim::EntityId id, sim::ItemKind kind) {
    sim::Item item;
    item.id = id;
    item.kind = kind;
    return item;
}

}  // namespace

// Every quality decorates the name its own way, and a plain item wears no
// marks.
// REQ-103
TEST(Items, NamesDecorateByQuality) {
    sim::Item knife = MakeItem(Id(1), sim::ItemKind::Knife);
    knife.material = sim::Material::Steel;
    EXPECT_EQ(sim::ItemName(knife), "steel knife");
    knife.quality = sim::Quality::Junk;
    EXPECT_EQ(sim::ItemName(knife), "xjunk steel knifex");
    knife.quality = sim::Quality::Plain;
    EXPECT_EQ(sim::ItemName(knife), "steel knife");
    knife.quality = sim::Quality::Fine;
    EXPECT_EQ(sim::ItemName(knife), "+steel knife+");
    knife.quality = sim::Quality::Superior;
    EXPECT_EQ(sim::ItemName(knife), "*steel knife*");
    knife.quality = sim::Quality::Exceptional;
    EXPECT_EQ(sim::ItemName(knife), "=steel knife=");
    knife.quality = sim::Quality::Masterwork;
    EXPECT_EQ(sim::ItemName(knife), "@steel knife@");
}

// A stack's name carries its count and plural name; one of a stack is the
// plain singular name.
// REQ-103
TEST(Items, StackNamesCarryTheCount) {
    sim::Item plates = MakeItem(Id(2), sim::ItemKind::Plate);
    plates.material = sim::Material::Ceramic;
    plates.count = 12;
    EXPECT_EQ(sim::ItemName(plates), "12 ceramic plates");
    plates.count = 1;
    EXPECT_EQ(sim::ItemName(plates), "ceramic plate");
    sim::Item cup = MakeItem(Id(3), sim::ItemKind::Cup);
    cup.material = sim::Material::Glass;
    cup.quality = sim::Quality::Fine;
    cup.count = 3;
    EXPECT_EQ(sim::ItemName(cup), "+3 glass cups+");
}

// The sixteen things of the city, each with a name of its own, a material and
// a price; what is eaten, drunk or used up stacks and does not wear.
// REQ-102
TEST(Items, SixteenKindsAndConsumablesStack) {
    constexpr auto kThings = static_cast<int>(sim::ItemKind::Parcel) + 1;
    EXPECT_EQ(kThings, 16);
    std::set<std::string_view> names;
    for (int index = 0; index < kThings; ++index) {
        const sim::ItemRules& rules = sim::RulesOf(static_cast<sim::ItemKind>(index));
        EXPECT_TRUE(names.insert(rules.name).second) << rules.name;
        EXPECT_GT(rules.materialCount, 0) << rules.name;
        EXPECT_GT(rules.basePrice, 0U) << rules.name;
    }
    for (const sim::ItemKind kind : {sim::ItemKind::Bottle, sim::ItemKind::Meal, sim::ItemKind::Snack,
                                     sim::ItemKind::Coolant}) {
        EXPECT_TRUE(sim::RulesOf(kind).stacks) << sim::ItemKindName(kind);
        EXPECT_EQ(sim::RulesOf(kind).wearPerUse, 0) << sim::ItemKindName(kind);
    }
}

// The table's wear numbers: a glass cup wears 10 and a steel one 2 at plain
// quality; a kind that wears never wears less than 1; a kind that is drunk,
// eaten or used up does not wear.
// REQ-103
TEST(Items, WearFollowsMaterialAndQuality) {
    sim::Item cup = MakeItem(Id(4), sim::ItemKind::Cup);
    cup.material = sim::Material::Glass;
    EXPECT_EQ(sim::WearOf(cup), 10);
    // Which materials a kind may have is validation's rule (P3); WearOf only
    // multiplies, so a steel cup wears 5 times steel's half.
    cup.material = sim::Material::Steel;
    EXPECT_EQ(sim::WearOf(cup), 2);
    sim::Item scanner = MakeItem(Id(5), sim::ItemKind::Scanner);
    scanner.material = sim::Material::Carbon;
    scanner.quality = sim::Quality::Masterwork;
    EXPECT_EQ(sim::WearOf(scanner), 1);
    sim::Item bottle = MakeItem(Id(6), sim::ItemKind::Bottle);
    bottle.material = sim::Material::Glass;
    EXPECT_EQ(sim::WearOf(bottle), 0);
}

// The price is the base times the quality's price multiplier.
// REQ-103
TEST(Items, PriceFollowsQuality) {
    sim::Item plate = MakeItem(Id(7), sim::ItemKind::Plate);
    plate.material = sim::Material::Ceramic;
    EXPECT_EQ(sim::PriceOf(plate), 4);
    plate.quality = sim::Quality::Junk;
    EXPECT_EQ(sim::PriceOf(plate), 2);
    sim::Item pistol = MakeItem(Id(8), sim::ItemKind::Pistol);
    pistol.material = sim::Material::Steel;
    pistol.quality = sim::Quality::Masterwork;
    EXPECT_EQ(sim::PriceOf(pistol), 1500);
}

// The index finds a room's items in id order, finds an item by its id and
// the first of a kind at a place.
TEST(Items, ItemIndexFindsPlacesInIdOrder) {
    std::vector<sim::Item> items{
        MakeItem(Id(3), sim::ItemKind::Cup),
        MakeItem(Id(10), sim::ItemKind::Plate),
        MakeItem(Id(20), sim::ItemKind::Cup),
        MakeItem(Id(40), sim::ItemKind::Battery),
    };
    // The city keeps items sorted by id; these are the four's places: a room,
    // two items of one room, and a robot's hand.
    items[0].where = Id(7);
    items[1].where = Id(5);
    items[2].where = Id(5);
    items[3].where = Id(9);

    sim::ItemIndex index;
    index.Build(items);

    const std::vector<sim::EntityId> inRoom = index.In(Id(5));
    ASSERT_EQ(inRoom.size(), 2U);
    EXPECT_EQ(inRoom[0], Id(10));
    EXPECT_EQ(inRoom[1], Id(20));
    EXPECT_TRUE(index.In(Id(777)).empty());

    const sim::Item* found = index.Find(Id(20));
    ASSERT_NE(found, nullptr);
    EXPECT_EQ(found->kind, sim::ItemKind::Cup);
    EXPECT_EQ(index.Find(Id(999)), nullptr);

    const sim::Item* firstCup = index.First(Id(5), sim::ItemKind::Cup);
    ASSERT_NE(firstCup, nullptr);
    EXPECT_EQ(firstCup->id, Id(20));
    EXPECT_EQ(index.First(Id(5), sim::ItemKind::Battery), nullptr);
}

namespace {

// The rooms whose stock the step's table fixes: every apartment its plates
// and cups, and each of these venues its equipment or stock (a charging bay,
// a repair shop and an arcade keep none).
bool StocksAt(sim::RoomKind kind) {
    switch (kind) {
        case sim::RoomKind::Apartment:
        case sim::RoomKind::Bar:
        case sim::RoomKind::Diner:
        case sim::RoomKind::Shop:
        case sim::RoomKind::Clinic:
        case sim::RoomKind::BlackMarket:
            return true;
        default:
            return false;
    }
}

// The workspaces that keep a tool: their name starts with the workspace of
// an industry whose tool is not none (step P2b's list).
bool WorkspaceKeepsTool(const std::string& name) {
    static const std::vector<std::string> kTools{"Smelting Bay", "Assembly Cell",
                                                 "Service Bay", "Server Hall"};
    for (const std::string& workspace : kTools) {
        if (name.starts_with(workspace)) {
            return true;
        }
    }
    return false;
}

}  // namespace

// StockCity fills a generated city's stock: every apartment its plates and
// cups, every bar, diner, shop, clinic and black market its equipment, every
// workspace that keeps a tool one tool per seat, the items sorted by id, and
// the count under six per robot. A save round trip keeps them all.
// REQ-106
TEST(Items, StockCityStocksVenuesHomesAndWorkplaces) {
    sim::CityParams params;
    params.residents = 2000;
    sim::Pcg32 random = sim::Pcg32::FromSeed(3);
    sim::EntityIdAllocator ids;
    sim::WorldState state;
    state.ids = ids;
    state.city = sim::GenerateCity(params, random, ids);
    ASSERT_FALSE(state.city.buildings.empty());
    sim::StockCity(state, 3);

    // Sorted by id, with no id twice: the ids come from the city's counter,
    // which had moved past every room before the first item was made.
    std::uint64_t lastId = 0;
    for (const sim::Item& item : state.items) {
        EXPECT_TRUE(item.id.IsValid());
        EXPECT_GT(item.id.value, lastId) << "items are sorted by id";
        lastId = item.id.value;
        EXPECT_EQ(item.place, sim::ItemPlace::Room);
        EXPECT_GE(item.condition, 0);
        EXPECT_LE(item.condition, 1000);
    }
    ASSERT_LT(state.items.size(), 6U * params.residents)
        << "stacks keep the count small";

    std::set<sim::EntityId> stocked;
    for (const sim::Item& item : state.items) {
        stocked.insert(item.where);
    }
    std::size_t stockedVenues = 0;
    std::size_t stockedApartments = 0;
    std::size_t stockedWorkspaces = 0;
    for (const sim::Building& building : state.city.buildings) {
        for (const sim::Room& room : building.rooms) {
            if (StocksAt(room.kind)) {
                ++stockedVenues;
                EXPECT_TRUE(stocked.contains(room.id)) << room.name;
                if (room.kind == sim::RoomKind::Apartment) {
                    ++stockedApartments;
                    // Its plates are a stack of homePlates per sleeper.
                    std::size_t plates = 0;
                    for (const sim::Item& item : state.items) {
                        if (item.where == room.id &&
                            item.kind == sim::ItemKind::Plate) {
                            EXPECT_EQ(item.count,
                                      static_cast<std::uint32_t>(
                                          state.settings.items.homePlates *
                                          sim::Sleeps(room.apartmentClass)));
                            ++plates;
                        }
                    }
                    EXPECT_EQ(plates, 1U) << room.name << " has one plate stack";
                }
            } else if (room.kind == sim::RoomKind::Workspace &&
                       WorkspaceKeepsTool(room.name)) {
                ++stockedWorkspaces;
                EXPECT_TRUE(stocked.contains(room.id)) << room.name;
            }
        }
    }
    EXPECT_GT(stockedVenues, 0U);
    EXPECT_GT(stockedApartments, 0U);
    EXPECT_GT(stockedWorkspaces, 0U) << "a 2000-robot city has workplaces";

    // The same seed stocks the same city, and a save round trip keeps every
    // item exactly. A fresh id counter gives the second city the same ids.
    sim::EntityIdAllocator fresh;
    sim::Pcg32 freshRandom = sim::Pcg32::FromSeed(3);
    sim::WorldState again;
    again.ids = fresh;
    again.city = sim::GenerateCity(params, freshRandom, fresh);
    sim::StockCity(again, 3);
    EXPECT_EQ(again.items, state.items);

    auto json = sim::SerializeWorld(state);
    ASSERT_TRUE(json.has_value()) << json.error();
    auto loaded = sim::DeserializeWorld(*json);
    ASSERT_TRUE(loaded.has_value()) << loaded.error();
    EXPECT_EQ(loaded->items, state.items);
}

// Body parts and garments: their own names, prices, wear and materials,
// neither stacks, and the item index finds what is worn on a robot.
// REQ-278
TEST(Items, BodyPartsAndGarmentsHaveTheirOwnWords) {
    sim::Item part = MakeItem(Id(11), sim::ItemKind::BodyPart);
    part.material = sim::Material::Steel;
    EXPECT_EQ(sim::ItemName(part), "steel body part");
    EXPECT_EQ(sim::RulesOf(sim::ItemKind::BodyPart).stacks, false);
    EXPECT_EQ(sim::RulesOf(sim::ItemKind::BodyPart).materialCount, 1);
    EXPECT_EQ(sim::RulesOf(sim::ItemKind::BodyPart).materials[0],
              sim::Material::Steel);
    EXPECT_EQ(sim::PriceOf(part), 40);
    part.quality = sim::Quality::Fine;
    EXPECT_EQ(sim::PriceOf(part), 60);
    // Fine wears 80 percent: 4 wears a use, steel's half, so 4 × 50 × 80
    // over 10000 leaves exactly 1.
    EXPECT_EQ(sim::WearOf(part), 1);

    sim::Item garment = MakeItem(Id(12), sim::ItemKind::Garment);
    garment.material = sim::Material::Fabric;
    EXPECT_EQ(sim::ItemName(garment), "fabric garment");
    EXPECT_EQ(sim::RulesOf(sim::ItemKind::Garment).stacks, false);
    EXPECT_EQ(sim::RulesOf(sim::ItemKind::Garment).materials[0],
              sim::Material::Fabric);
    EXPECT_EQ(sim::PriceOf(garment), 15);
    garment.quality = sim::Quality::Junk;
    EXPECT_EQ(sim::PriceOf(garment), 7);
    // Junk wears twice: 8 × fabric's whole × 200 over 10000 is 16.
    EXPECT_EQ(sim::WearOf(garment), 16);

    // What is worn on a robot: the index finds it in id order.
    std::vector<sim::Item> worn{MakeItem(Id(13), sim::ItemKind::BodyPart),
                                MakeItem(Id(14), sim::ItemKind::Garment)};
    for (sim::Item& item : worn) {
        item.place = sim::ItemPlace::Worn;
        item.where = Id(9);
    }
    sim::ItemIndex index;
    index.Build(worn);
    const std::vector<sim::EntityId> onRobot = index.In(Id(9));
    ASSERT_EQ(onRobot.size(), 2U);
    EXPECT_EQ(onRobot[0], Id(13));
    EXPECT_EQ(onRobot[1], Id(14));
    EXPECT_NE(index.First(Id(9), sim::ItemKind::Garment), nullptr);
}