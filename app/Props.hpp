#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <vector>

#include <glm/ext/vector_float3.hpp>

#include "Finish.hpp"
#include "Transform.hpp"

namespace mechapunk {

// One box of a prop, in meters. The box's base-center sits at `pivot + base`
// before rotating by `angleX` degrees around the X axis through `pivot`, so
// limbs can swing about a joint. Colors are as they show on screen (sRGB), in
// [0, 1]; the renderer turns them to linear light (LinearColor).
struct PropPart {
    glm::vec3 pivot{0.0F};
    glm::vec3 base{0.0F};
    glm::vec3 size{1.0F};
    float angleX{};
    glm::vec3 color{1.0F};
    // Takes the color the prop is placed with instead of `color`.
    bool tinted{false};
    // Drawn see-through, like a window pane.
    bool glass{false};
    // Gives off light of its own color, like a neon tube, a bulb or a screen.
    bool glows{false};
    // Furniture is matte unless it says.
    Finish finish{Finish::Matte};
};

// A piece of furniture or equipment made of boxes, standing on y = 0 with
// its front facing +z. A catalog entry could later point to a model file
// instead; everything that places props only uses the kind.
using PropModel = std::vector<PropPart>;

enum class PropKind : std::uint8_t {
    // Homes.
    Bed,
    Nightstand,
    Wardrobe,
    Sofa,
    CoffeeTable,
    WallScreen,
    KitchenCounter,
    Fridge,
    DiningTable,
    Chair,
    Toilet,
    Sink,
    Shower,
    Rug,
    Plant,
    // Stores.
    BarCounter,
    BottleShelf,
    Stool,
    BarTable,
    Booth,
    ChargingPod,
    Workbench,
    CarLift,
    PartsShelf,
    ArcadeCabinet,
    GoodsShelf,
    Checkout,
    // Workplaces.
    Furnace,
    Conveyor,
    RobotArm,
    Desk,
    ServerRack,
    PrepTable,
    // Building.
    Stairs,
    ElevatorDoors,
    Door,
    // Lighting: a pendant hanging from the ceiling, and a street lamp whose
    // head reaches 1.6 m out over +z at 6 m.
    CeilingLamp,
    StreetLamp,
    // Clinic: a table a robot lies on under a repair arm.
    RepairCradle,
    // Black market: a trestle stall with goods, and a crate of parts.
    MarketStall,
    Crate,
    // Parks.
    Tree,
    Bench,
    // On the table in front of an occupied spot, base on the table top.
    Drink,
    Meal,
    Mug,
    // A shopping basket in the right hand of a robot standing at the origin.
    Basket,
};

inline constexpr int kPropKinds = 47;

[[nodiscard]] const PropModel& Prop(PropKind kind);

// Calls `part` with the transform of every part of `model` placed at `origin`,
// turned by `yawDegrees` and tipped by `tiltDegrees`.
// REQ-258
void ForEachPropPart(const PropModel& model, glm::vec3 origin, float yawDegrees, float tiltDegrees, float scale,
                     const std::function<void(const PropPart&, const Transform&)>& part);

// How a robot uses a spot (FloorRooms.hpp).
enum class Pose : std::uint8_t { Standing, Walking, Sitting, Lying };

}  // namespace mechapunk
