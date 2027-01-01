// REQ-258

#include "ObjectList.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <format>
#include <set>

#include "BuildingKit.hpp"
#include "Props.hpp"
#include "mechapunk/sim/Items.hpp"
#include "mechapunk/sim/Wardrobe.hpp"
#include "mechapunk/sim/architect/KitPlan.hpp"

namespace mechapunk {

namespace {

constexpr std::array<const char*, kObjectGroups> kGroups{
    "buildings", "furniture", "building parts", "street", "metro",
    "robots",    "robot parts and clothes",     "other items", "old box props"};

constexpr std::array<const char*, kLabStyles> kStyles{
    "dorm",       "slab",       "setback",     "terraced",     "gallery",       "point tower",
    "skyscraper", "twin towers", "office tower", "shed",        "mall",          "mini market",
    "cinema",     "theater",    "police station", "hospital",   "warehouse",     "factory",
    "city hall"};

// In the order of Ornament, without None.
constexpr std::array<const char*, kOrnaments - 1> kOrnamentNames{
    "sunburst",       "chevron frieze",  "relief panel",   "spire",          "door portal",     "robot mask",
    "roof vent",      "casement window", "grid window",    "french window",  "shutter window",  "air conditioner",
    "sash window",    "two-pane sash",   "six-pane sash",  "window surround", "window grille",  "window unit",
    "box fan",        "overhang brace",  "wall slope down", "wall slope up",
    "double bed",     "single bed",      "sofa",           "desk",           "chair",           "wardrobe",
    "kitchen",        "fridge",          "dining table",   "toilet",         "shower",          "washbasin",
    "wall screen",    "shop shelf",      "shop counter",   "bench",          "potted plant",    "workbench",
    "machine",        "pallet rack",     "seat row",       "hospital bed",   "door frame",      "door",
    "clothes rack",   "cafe table",      "bar stool",      "bar counter",    "back bar",        "food counter",
    "emblem",         "carton",         "bottle",         "arcade machine", "charging post",
    "open carton",    "can",            "food pouch",     "cup",            "small case",      "shopping bag",
    "lift car",       "lift door"};

// Ornaments no generated building has; ObjectListTests holds this against them.
constexpr std::array kUnusedOrnaments{Ornament::Spire, Ornament::Brace, Ornament::ClothesRack};

// In the order of PropKind.
constexpr std::array<const char*, kPropKinds> kProps{
    "bed",            "nightstand",     "wardrobe",       "sofa",           "coffee table",  "wall screen",
    "kitchen counter", "fridge",        "dining table",   "chair",          "toilet",        "sink",
    "shower",         "rug",            "plant",          "bar counter",    "bottle shelf",  "stool",
    "bar table",      "booth",          "charging pod",   "workbench",      "car lift",      "parts shelf",
    "arcade cabinet", "goods shelf",    "checkout",       "furnace",        "conveyor",      "robot arm",
    "desk",           "server rack",    "prep table",     "stairs",         "elevator doors", "door",
    "ceiling lamp",   "street lamp",    "repair cradle",  "market stall",   "crate",         "tree",
    "park bench",     "drink",          "meal",           "mug"};

std::string Lower(std::string_view text) {
    std::string lower(text);
    for (char& c : lower) {
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    return lower;
}

// "BomberJoggers" reads "bomber joggers".
std::string Words(std::string_view name) {
    std::string words;
    for (std::size_t index = 0; index < name.size(); ++index) {
        const auto c = static_cast<unsigned char>(name[index]);
        if (index > 0 && (std::isupper(c) != 0 || std::isdigit(c) != 0)) {
            words += ' ';
        }
        words += static_cast<char>(std::tolower(c));
    }
    return words;
}

std::vector<Object> MakeObjects() {
    std::vector<Object> objects;
    const auto add = [&](ObjectGroup group, std::string name, ObjectKind kind, std::size_t source = 0,
                         bool used = true, bool hasModel = true) {
        objects.push_back({.group = group, .name = std::move(name), .kind = kind, .source = source, .used = used,
                           .hasModel = hasModel});
    };
    for (std::size_t style = 0; style < kStyles.size(); ++style) {
        add(ObjectGroup::Buildings, kStyles.at(style), ObjectKind::Building, style);
    }
    // Furniture first, then the parts of buildings.
    for (const ObjectGroup group : {ObjectGroup::Furniture, ObjectGroup::BuildingParts}) {
        for (std::size_t source = 1; source < kOrnaments; ++source) {
            const auto ornament = static_cast<Ornament>(source);
            if ((ornament >= Ornament::Bed) == (group == ObjectGroup::Furniture)) {
                add(group, kOrnamentNames.at(source - 1), ObjectKind::Ornament, source,
                    std::ranges::find(kUnusedOrnaments, ornament) == kUnusedOrnaments.end());
            }
        }
    }
    // The props the city draws are seen in the street.
    for (const PropKind kind : {PropKind::StreetLamp, PropKind::Tree, PropKind::Bench}) {
        add(ObjectGroup::Street, kProps.at(static_cast<std::size_t>(kind)), ObjectKind::Prop,
            static_cast<std::size_t>(kind));
    }
    add(ObjectGroup::Street, "park", ObjectKind::Park);
    add(ObjectGroup::Street, "central square", ObjectKind::Square);
    add(ObjectGroup::Street, "monument", ObjectKind::Monument);
    add(ObjectGroup::Street, "city hall clock", ObjectKind::Clock);
    add(ObjectGroup::Street, "central station", ObjectKind::StationHall);
    add(ObjectGroup::Street, "sign", ObjectKind::Sign);
    add(ObjectGroup::Metro, "train", ObjectKind::Train);
    add(ObjectGroup::Metro, "intercity train", ObjectKind::IntercityTrain);
    add(ObjectGroup::Metro, "station platform", ObjectKind::Platform);
    add(ObjectGroup::Metro, "viaduct", ObjectKind::Viaduct);
    add(ObjectGroup::Metro, "buffer stop", ObjectKind::BufferStop);
    add(ObjectGroup::Metro, "depot", ObjectKind::Depot);

    std::set<std::string_view> worn;
    std::set<sim::WardrobeStyle> styles;
    for (const sim::Outfit& outfit : sim::OutfitsForNewRobots()) {
        worn.insert(outfit.suit->garments.begin(), outfit.suit->garments.end());
        styles.insert(outfit.style);
    }
    // REQ-328
    const sim::Suit& uniform = sim::CourierUniform();
    worn.insert(uniform.garments.begin(), uniform.garments.end());
    const std::vector<sim::Outfit>& outfits = sim::Outfits();
    constexpr std::array<const char*, 4> kBodyStyles{"standard", "heavy", "light", "feminine"};
    for (std::size_t index = 0; index < outfits.size(); ++index) {
        const sim::Outfit& outfit = outfits.at(index);
        add(ObjectGroup::Robots,
            std::format("{}, {}", Words(outfit.suit->name), kBodyStyles.at(static_cast<std::size_t>(outfit.style))),
            ObjectKind::Outfit, index, outfit.suit->forNewRobots || outfit.suit == &uniform);
    }
    const std::vector<sim::Design>& designs = sim::Designs();
    for (std::size_t index = 0; index < designs.size(); ++index) {
        const sim::Design& design = designs.at(index);
        const bool used = design.kind == sim::ItemKind::Garment ? worn.contains(design.name)
                                                                : !design.style || styles.contains(*design.style);
        add(ObjectGroup::Parts, DesignName(design.name), ObjectKind::Design, index, used);
    }
    // The kinds before BodyPart are the items no model was made for.
    for (std::size_t kind = 0; kind < static_cast<std::size_t>(sim::ItemKind::BodyPart); ++kind) {
        add(ObjectGroup::OtherItems, Lower(sim::ItemKindName(static_cast<sim::ItemKind>(kind))), ObjectKind::Item, kind,
            true, false);
    }
    for (std::size_t source = 0; source < kPropKinds; ++source) {
        const auto kind = static_cast<PropKind>(source);
        if (kind != PropKind::StreetLamp && kind != PropKind::Tree && kind != PropKind::Bench) {
            add(ObjectGroup::OldProps, kProps.at(source), ObjectKind::Prop, source, false);
        }
    }
    return objects;
}

}  // namespace

// "Body_LeftHand_Heavy" reads "heavy left hand", "Body_Face2" "face 2"; a
// garment keeps its name.
std::string DesignName(std::string_view name) {
    constexpr std::string_view kBody = "Body_";
    if (!name.starts_with(kBody)) {
        return std::string(name);
    }
    std::string_view part = name.substr(kBody.size());
    std::string style;
    if (const std::size_t split = part.find('_'); split != std::string_view::npos) {
        style = Lower(part.substr(split + 1)) + " ";
        part = part.substr(0, split);
    }
    return style + Words(part);
}

const char* GroupName(ObjectGroup group) { return kGroups.at(static_cast<std::size_t>(group)); }

const std::vector<Object>& Objects() {
    static const std::vector<Object> objects = MakeObjects();
    return objects;
}

std::vector<const Object*> SearchObjects(std::string_view text) {
    const std::string wanted = Lower(text);
    std::vector<const Object*> found;
    for (const Object& object : Objects()) {
        if (Lower(object.name).contains(wanted)) {
            found.push_back(&object);
        }
    }
    return found;
}

std::vector<const Object*> FindObjects(std::string_view name) {
    const std::string wanted = Lower(name);
    std::vector<const Object*> found;
    for (const Object& object : Objects()) {
        const std::string own = Lower(object.name);
        if (own == wanted || std::format("{}/{}", GroupName(object.group), own) == wanted) {
            found.push_back(&object);
        }
    }
    return found;
}

}  // namespace mechapunk
