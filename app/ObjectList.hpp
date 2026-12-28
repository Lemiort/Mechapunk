#pragma once

// REQ-258
// Every object the viewer can show, under the name it has in the game
// (specs/006-object-viewer/data-model.md "Object"). No graphics card is needed.

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace mechapunk {

enum class ObjectGroup : std::uint8_t {
    Buildings,
    Furniture,
    BuildingParts,
    Street,
    Metro,
    Robots,
    Parts,  // Robot parts and clothes.
    OtherItems,
    OldProps,
};
inline constexpr int kObjectGroups = 9;
[[nodiscard]] const char* GroupName(ObjectGroup group);

// What an object is made from; `source` counts within it.
enum class ObjectKind : std::uint8_t {
    Building,    // a LabStyle
    Ornament,    // an Ornament
    Prop,        // a PropKind
    Design,      // an index in sim::Designs()
    Outfit,      // an index in sim::Outfits()
    Item,        // an ItemKind without a model
    Park,
    Square,
    Monument,
    Clock,
    StationHall,
    Sign,
    Train,
    IntercityTrain,
    Platform,
    Viaduct,
    BufferStop,
    Depot,
};

struct Object {
    ObjectGroup group;
    std::string name;
    ObjectKind kind;
    std::size_t source{};
    bool used{true};      // The game shows it.
    bool hasModel{true};  // False: a plain box stands for it.
};

// A design's everyday name: "Body_LeftHand_Heavy" reads "heavy left hand"; a
// garment keeps its own.
[[nodiscard]] std::string DesignName(std::string_view name);
// All objects, group by group.
[[nodiscard]] const std::vector<Object>& Objects();
// Those whose name has `text` in it, whatever the case.
[[nodiscard]] std::vector<const Object*> SearchObjects(std::string_view text);
// Those of exactly this name, or "group/name": two or more when two groups have it.
[[nodiscard]] std::vector<const Object*> FindObjects(std::string_view name);

}  // namespace mechapunk
