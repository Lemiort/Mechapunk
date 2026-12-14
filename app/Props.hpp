#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

#include <glm/ext/vector_float3.hpp>

#include "Finish.hpp"

namespace mechapunk {

// A model a prop's box can be drawn as (PropPart::mesh).
enum class PartMesh : std::uint8_t {
    None,
    RobotHead,
    RobotTorso,
    RobotUpperArm,
    RobotForearm,
    RobotHand,
    RobotThigh,
    RobotShin,
    RobotFoot,
    Count
};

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
    // The model the box is drawn as, stretched onto it (PartMeshName); none
    // draws the box itself, as does a model that did not load.
    PartMesh mesh{PartMesh::None};
    // Robots are painted steel (satin); furniture is matte unless it says.
    Finish finish{Finish::Matte};
};
inline constexpr std::size_t kPartMeshes = static_cast<std::size_t>(PartMesh::Count);
// The model of a part's mesh: "robot_head" for models/robot/robot_head.obj,
// each modelled at its box's size with the box's base centred on its origin
// (assets/forma/robot_*.forma); "" for none.
[[nodiscard]] const char* PartMeshName(PartMesh mesh);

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

[[nodiscard]] const PropModel& Prop(PropKind kind);

enum class Pose : std::uint8_t { Standing, Walking, Sitting, Lying };

// What a walking robot carries home.
enum class Carried : std::uint8_t { Nothing, ShoppingBag, Parcel };

// What a robot's body shows on its figure (task L, step L14): worn legs limp,
// a lost hand is not drawn, a badly damaged part wears a dark dent, and what
// the hands hold is in them.
struct FigureBody {
    bool limp{false};
    bool leftHand{true};
    bool rightHand{true};
    // One bit for each part below `kDentCondition`, counted as sim::BodyPart.
    std::uint8_t dents{0};
    bool shopping{false};
    bool parcel{false};
    bool baton{false};
    bool tool{false};
};

// Condition below which a part wears a dent.
inline constexpr std::int32_t kDentCondition = 300;

// A humanoid robot about 1.7 m tall, facing +z with its feet on y = 0 (or,
// lying, on its back along -z). `phase` animates walking, in radians.
[[nodiscard]] PropModel RobotFigure(Pose pose, float phase, glm::vec3 accent,
                                    const FigureBody& body);
[[nodiscard]] PropModel RobotFigure(Pose pose, float phase, glm::vec3 accent,
                                    Carried carried = Carried::Nothing);

}  // namespace mechapunk
