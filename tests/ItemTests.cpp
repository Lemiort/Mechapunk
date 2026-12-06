#include <gtest/gtest.h>

#include <cstdint>
#include <vector>

#include "mechapunk/sim/Items.hpp"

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

// The table's wear numbers: a glass cup wears 10 and a steel one 2 at plain
// quality; a kind that wears never wears less than 1; a kind that is drunk,
// eaten or used up does not wear.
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