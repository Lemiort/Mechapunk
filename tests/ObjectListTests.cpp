// REQ-258: the viewer's list of objects, and which of them the game never shows.

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <regex>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "BuildingKit.hpp"
#include "ObjectList.hpp"
#include "Props.hpp"
#include "mechapunk/sim/City.hpp"
#include "mechapunk/sim/Wardrobe.hpp"
#include "mechapunk/sim/architect/BuildingPlan.hpp"

using namespace mechapunk;

namespace {

std::vector<const Object*> OfKind(ObjectKind kind) {
    std::vector<const Object*> found;
    for (const Object& object : Objects()) {
        if (object.kind == kind) {
            found.push_back(&object);
        }
    }
    return found;
}

// Every source from `first` to `count - 1` once, and no other.
void ExpectSources(ObjectKind kind, std::size_t first, std::size_t count) {
    std::multiset<std::size_t> sources;
    for (const Object* object : OfKind(kind)) {
        sources.insert(object->source);
    }
    EXPECT_EQ(sources.size(), count - first);
    for (std::size_t source = first; source < count; ++source) {
        EXPECT_EQ(sources.count(source), 1U) << "kind " << static_cast<int>(kind) << " source " << source;
    }
}

}  // namespace

TEST(ObjectList, EveryThingIsListedOnce) {
    ExpectSources(ObjectKind::Building, 0, kLabStyles);
    ExpectSources(ObjectKind::Ornament, 1, kOrnaments);
    ExpectSources(ObjectKind::Prop, 0, kPropKinds);
    ExpectSources(ObjectKind::Design, 0, sim::Designs().size());
    ExpectSources(ObjectKind::Outfit, 0, sim::Outfits().size());
    ExpectSources(ObjectKind::Item, 0, static_cast<std::size_t>(sim::ItemKind::BodyPart));
    for (const ObjectKind composed : {ObjectKind::Park, ObjectKind::Square, ObjectKind::Monument, ObjectKind::Clock, ObjectKind::StationHall,
                                      ObjectKind::Sign, ObjectKind::Train, ObjectKind::IntercityTrain, ObjectKind::Platform,
                                      ObjectKind::Viaduct, ObjectKind::BufferStop, ObjectKind::Depot}) {
        EXPECT_EQ(OfKind(composed).size(), 1U);
    }
}

TEST(ObjectList, NamesAreUniqueInTheirGroup) {
    std::set<std::pair<ObjectGroup, std::string>> names;
    for (const Object& object : Objects()) {
        EXPECT_FALSE(object.name.empty());
        EXPECT_TRUE(names.insert({object.group, object.name}).second) << object.name;
    }
}

TEST(ObjectList, GroupsFollowTheKind) {
    for (const Object& object : Objects()) {
        switch (object.kind) {
            case ObjectKind::Building: EXPECT_EQ(object.group, ObjectGroup::Buildings); break;
            case ObjectKind::Ornament:
                EXPECT_EQ(object.group, object.source >= static_cast<std::size_t>(Ornament::Bed)
                                            ? ObjectGroup::Furniture
                                            : ObjectGroup::BuildingParts);
                break;
            case ObjectKind::Prop: {
                const auto prop = static_cast<PropKind>(object.source);
                const bool street = prop == PropKind::StreetLamp || prop == PropKind::Tree || prop == PropKind::Bench;
                EXPECT_EQ(object.group, street ? ObjectGroup::Street : ObjectGroup::OldProps) << object.name;
                break;
            }
            case ObjectKind::Park:
            case ObjectKind::Square:
            case ObjectKind::Monument:
            case ObjectKind::Clock:
            case ObjectKind::StationHall:
            case ObjectKind::Sign: EXPECT_EQ(object.group, ObjectGroup::Street); break;
            case ObjectKind::Design: EXPECT_EQ(object.group, ObjectGroup::Parts); break;
            case ObjectKind::Outfit: EXPECT_EQ(object.group, ObjectGroup::Robots); break;
            case ObjectKind::Item: EXPECT_EQ(object.group, ObjectGroup::OtherItems); break;
            default: EXPECT_EQ(object.group, ObjectGroup::Metro); break;
        }
        EXPECT_EQ(object.hasModel, object.kind != ObjectKind::Item) << object.name;
    }
}

TEST(ObjectList, UnusedOrnamentsAreThoseNoBuildingHas) {
    // Cartons and bottles are drawn from the stock, not planned with the building
    // (REQ-329); arcades and charging bays are furnished by a city's businesses (REQ-338).
    std::set<Ornament> placed{Ornament::Carton, Ornament::Bottle, Ornament::ArcadeCabinet, Ornament::Charger};
    // Nor are open cartons, what is in them, shopping bags and lifts (REQ-350).
    for (auto own = static_cast<std::size_t>(Ornament::CartonOpen); own < kOrnaments; ++own) {
        placed.insert(static_cast<Ornament>(own));
    }
    const float floorHeight = PlanParamsOf(sim::Building{}).floorHeight;
    const auto missing = [&] {
        return std::ranges::any_of(OfKind(ObjectKind::Ornament), [&](const Object* object) {
            return object->used && !placed.contains(static_cast<Ornament>(object->source));
        });
    };
    // At least four seeds of every style and size; some ornaments need a rare
    // seed, so more are taken while one that is marked used has not turned up.
    for (std::uint64_t seed = 0; seed < 4 || (seed < 40 && missing()); ++seed) {
        for (int index = 0; index < kLabStyles; ++index) {
            const auto style = static_cast<LabStyle>(index);
            const StyleRules& rules = RulesOf(style);
            for (int size = 0; size < 3; ++size) {
                for (int height = 0; height < 3; ++height) {
                    KitParams params = DefaultsOf(style);
                    params.floorHeight = floorHeight;
                    params.lotWidth = rules.minWidth + ((rules.maxWidth - rules.minWidth) * static_cast<float>(size) / 2.0F);
                    params.lotDepth = rules.minDepth + ((rules.maxDepth - rules.minDepth) * static_cast<float>(size) / 2.0F);
                    params.floors = rules.minFloors + ((rules.maxFloors - rules.minFloors) * height / 2);
                    params.seed = 1 + (seed * 7919) + (static_cast<std::uint64_t>(size) * 101) +
                                  (static_cast<std::uint64_t>(height) * 1009) +
                                  (static_cast<std::uint64_t>(index) * 31337);
                    // The city builds the shell without rooms; an opened floor has them.
                    for (const bool interiors : {false, true}) {
                        params.interiors = interiors;
                        for (const KitPiece& piece : GenerateBuilding(Clamped(params))) {
                            placed.insert(piece.ornament);
                        }
                    }
                }
            }
        }
    }
    for (const Object* object : OfKind(ObjectKind::Ornament)) {
        EXPECT_EQ(object->used, placed.contains(static_cast<Ornament>(object->source))) << object->name;
    }
}

TEST(ObjectList, UsedPropsAreThoseTheGameNames) {
    std::set<std::string> named;
    const std::regex use(R"(PropKind::(\w+))");
    for (const auto& entry : std::filesystem::directory_iterator(MECHAPUNK_APP_DIR)) {
        const std::string file = entry.path().filename().string();
        if (!entry.is_regular_file() || file.starts_with("Props.") || file.starts_with("ObjectList.")) {
            continue;
        }
        std::ifstream in(entry.path(), std::ios::binary);
        const std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        EXPECT_EQ(text.find("using enum PropKind"), std::string::npos) << file;
        for (auto match = std::sregex_iterator(text.begin(), text.end(), use); match != std::sregex_iterator(); ++match) {
            named.insert((*match)[1].str());
        }
    }
    // The enum's names, in order, to tell a kind from its number.
    std::ifstream in(std::filesystem::path(MECHAPUNK_APP_DIR) / "Props.hpp", std::ios::binary);
    std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    const std::size_t from = text.find("enum class PropKind");
    text = text.substr(from, text.find("};", from) - from);
    text = std::regex_replace(text, std::regex("//[^\n]*"), "");
    text = text.substr(text.find('{') + 1);
    std::vector<std::string> kinds;
    const std::regex word(R"(\b([A-Z]\w*)\b)");
    for (auto match = std::sregex_iterator(text.begin(), text.end(), word); match != std::sregex_iterator(); ++match) {
        kinds.push_back((*match)[1].str());
    }
    ASSERT_EQ(kinds.size(), static_cast<std::size_t>(kPropKinds));
    for (const Object* object : OfKind(ObjectKind::Prop)) {
        EXPECT_EQ(object->used, named.contains(kinds.at(object->source))) << object->name;
    }
}

// Or when couriers are seen in them. REQ-328
TEST(ObjectList, RobotThingsAreUsedWhenNewRobotsCanGetThem) {
    std::set<std::string_view> worn;
    std::set<sim::WardrobeStyle> styles;
    for (const sim::Outfit& outfit : sim::OutfitsForNewRobots()) {
        worn.insert(outfit.suit->garments.begin(), outfit.suit->garments.end());
        styles.insert(outfit.style);
    }
    const sim::Suit& uniform = sim::CourierUniform();
    worn.insert(uniform.garments.begin(), uniform.garments.end());
    for (const Object* object : OfKind(ObjectKind::Design)) {
        const sim::Design& design = sim::Designs().at(object->source);
        const bool can = design.kind == sim::ItemKind::Garment ? worn.contains(design.name)
                                                               : !design.style || styles.contains(*design.style);
        EXPECT_EQ(object->used, can) << object->name;
    }
    for (const Object* object : OfKind(ObjectKind::Outfit)) {
        const sim::Suit* suit = sim::Outfits().at(object->source).suit;
        EXPECT_EQ(object->used, suit->forNewRobots || suit == &uniform) << object->name;
    }
    for (const Object& object : Objects()) {
        if (object.group == ObjectGroup::Buildings || object.group == ObjectGroup::Metro ||
            object.kind == ObjectKind::Park || object.kind == ObjectKind::Square ||
            object.kind == ObjectKind::Monument || object.kind == ObjectKind::Clock || object.kind == ObjectKind::Sign) {
            EXPECT_TRUE(object.used) << object.name;
        }
    }
}

TEST(ObjectList, OnlyTheClearRaincoatsOutfitsAreUnused) {
    int unused = 0;
    for (const Object* object : OfKind(ObjectKind::Outfit)) {
        if (!object->used) {
            ++unused;
            EXPECT_TRUE(object->name.contains("rain")) << object->name;
        }
    }
    EXPECT_EQ(unused, 4);
}

TEST(ObjectList, ObjectsAreFoundByName) {
    ASSERT_EQ(FindObjects("wardrobe").size(), 2U);  // The furniture and the old box prop.
    EXPECT_EQ(FindObjects("furniture/wardrobe").size(), 1U);
    EXPECT_EQ(FindObjects("bomber joggers, standard").size(), 1U);
    ASSERT_EQ(FindObjects("hospital bed").size(), 1U);
    EXPECT_EQ(FindObjects("HOSPITAL BED").front()->kind, ObjectKind::Ornament);
    EXPECT_EQ(FindObjects("street/street lamp").size(), 1U);
    EXPECT_TRUE(FindObjects("no such thing").empty());
    EXPECT_TRUE(FindObjects("hospital be").empty());
    EXPECT_GE(SearchObjects("bed").size(), 3U);
    EXPECT_EQ(SearchObjects("").size(), Objects().size());
}
