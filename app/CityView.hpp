#pragma once

#include <array>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <tuple>
#include <unordered_map>
#include <utility>
#include <vector>

#include <glm/ext/vector_float3.hpp>

#include "Sky.hpp"
#include "BuildingBatches.hpp"
#include "GameRenderer.hpp"
#include "Interior.hpp"
#include "FloorRooms.hpp"
#include "InteriorCut.hpp"
#include "KitLook.hpp"
#include "Light.hpp"
#include "Material.hpp"
#include "KitPlans.hpp"
#include "ParkPlan.hpp"
#include "MeshBatch.hpp"
#include "Mesh.hpp"
#include "Props.hpp"
#include "RenderQueue.hpp"
#include "Scene.hpp"
#include "SimulationHost.hpp"
#include "InfraLook.hpp"
#include "LabVertex.hpp"
#include "ModelSet.hpp"
#include "TrackCells.hpp"
#include "TrainLook.hpp"
#include "TrainModels.hpp"
#include "Transform.hpp"
#include "mechapunk/sim/City.hpp"
#include "mechapunk/sim/Land.hpp"
#include "mechapunk/sim/Metro.hpp"
#include "mechapunk/sim/Random.hpp"

namespace mechapunk {

struct Ray {
    glm::vec3 origin{0.0F};
    glm::vec3 direction{0.0F, 0.0F, -1.0F};  // Normalized.
};

// What the player has opened and selected. Ids are none when unset.
struct Selection {
    // Building shown as a cutaway, and the floor being looked at.
    sim::EntityId building;
    std::uint32_t floor{};
    sim::EntityId room;
    sim::EntityId robot;
    // The organization shown in the inspector; the camera and the cutaway
    // ignore it.
    sim::EntityId organization;
    // A gang selected from the Statistics window or a member's page.
    sim::EntityId gang;
    // The building site being looked at: the id of the building whose project
    // is raising it (see sim::Project), set by a project link; the camera and
    // the cutaway ignore it, as they ignore the gang.
    sim::EntityId project;
    // A metro line or a station shown in the inspector, by index (task N,
    // step N9); UINT32_MAX when none.
    std::uint32_t line{UINT32_MAX};
    std::uint32_t station{UINT32_MAX};
};

// What a click hit: a robot, a room of the open building, or a building.
struct Pick {
    sim::EntityId building;
    sim::EntityId room;
    sim::EntityId robot;
};

// Plain geometry the view draws and the code that follows a robot's route
// (RouteWalks.hpp) picks points from: where a train and its cars are, a
// platform of the guideway and the stairs at one of its ends. Namespace types,
// so both can share them without a CityView, which needs a renderer to exist.
// Units are kUnitsPerMeter per meter, y up from the street.
struct CarPose {
    glm::vec3 position;
    glm::vec3 forward;
};

struct TrainPose {
    glm::vec3 position;
    glm::vec3 forward;
    // Each car's middle and the way it faces, in the order of kCarOffsets
    // (the one behind the train's middle first): on a curve they follow
    // the track rather than the train's middle.
    std::array<CarPose, 2> cars{};
};

// A platform of the guideway: its middle on its track's top, the way along it,
// and the way out from the track to it.
struct PlatformFrame {
    glm::vec3 middle;
    glm::vec3 along;
    glm::vec3 out;
};

// The stairs at one end of a platform: the top beside its edge and the bottom
// on the pavement past its end.
struct Stairs {
    glm::vec3 top;
    glm::vec3 bottom;
};

// A point of a robot's walk. Indoor points belong to a building floor.
// Namespace type, so the route-following code (RouteWalks.hpp) and the
// layout tests can build walks without a CityView; `CityView` keeps a
// `WalkPoint` alias over it.
struct WalkPoint {
    glm::vec3 position;
    float spread;  // How far robots fan out across the street, 0 to 1.
    sim::EntityId building;  // None outdoors.
    std::uint32_t floor;
};

// Turns the simulated city into render commands at real-world scale: streets,
// buildings with windows, robots walking outside, and the open building as a
// cutaway with walls, doors, windows, furniture and robots in their rooms.
// Owned and used on the render thread.
class CityView {
public:
    class RobotCast* cast{};  // REQ-282
    // Render units per meter: one unit is 20 m.
    static constexpr float kUnitsPerMeter = 0.05F;
    static constexpr float kFloorHeight = kFloorHeightMeters * kUnitsPerMeter;

    // `prepared` is what the boot prepared (task AH4): the kit's, the
    // robot parts' and the trains' meshes build from its models when it
    // has them. `progress` hears how many buildings are made.
    CityView(const sim::City& city, std::uint64_t seed, RenderAssets& assets,
             const BootAssets* prepared = nullptr, const std::function<void(std::size_t)>& progress = {});
    CityView(const CityView&) = delete;
    CityView& operator=(const CityView&) = delete;
    CityView(CityView&&) = delete;
    CityView& operator=(CityView&&) = delete;
    ~CityView() = default;

    // Adds the lights the city owns (sun, sky, a faint fill for open
    // buildings, neon signs, street lamps and the lamps of an open floor) to
    // `scene`.
    void AddLights(Scene& scene);
    // Gives every sign added since (a building a project raised, task I,
    // step I4) a point light, and takes the lights of removed buildings'
    // signs over first. Call once a frame before UpdateLights.
    void SyncLights(Scene& scene);
    // Day-night cycle, street lamps at night, and the lamps switched on in
    // the open floor as of the last Submit.
    // `focus` is where the camera looks: only the neon and street lamps
    // nearest it light the scene, the rest show by their glow alone.
    // `overcast`, 0 to 1, dims the sun and sky while it rains.
    void UpdateLights(Scene& scene, double minuteOfDay,
                      const Selection& selection, glm::vec3 focus,
                      float overcast) const;
    // 0 at night, 1 in full daylight, easing through dawn and dusk.
    [[nodiscard]] static float DaylightAt(double minuteOfDay);
    // From the city toward the sun (unit length); below the horizon at night.
    [[nodiscard]] static glm::vec3 TowardSun(double minuteOfDay);
    // The way the sun's light travels; never quite level.
    [[nodiscard]] static glm::vec3 SunWay(double minuteOfDay);
    // The sky drawn behind the city (NEE's atmosphere model): the sun where
    // the sun light comes from, a moon opposite, stars, the city's glow at
    // night and clouds in rain (`overcast`, 0 to 1).
    [[nodiscard]] static SkySettings SkyAt(double minuteOfDay, float overcast);
    // The sky's mean color, which the sky light takes.
    [[nodiscard]] static glm::vec3 SkyLightOf(const SkySettings& sky);

    // Queues the city and robots for one frame and remembers where things
    // were drawn, for PickAt. Robots outdoors are drawn `streetFigureScale`
    // times life size so they stay visible from far away.
    // Navigation debug lines (CityNavigation.cpp), made while shown.
    bool showNavigation{false};
    [[nodiscard]] const std::vector<LabVertex>& NavigationLines() const { return navLines_; }
    // `eye` is the camera, for how simply far things are drawn.
    void Submit(RenderQueue& queue, const WorldFrame& frame, double renderTick,
                const Selection& selection, float streetFigureScale, glm::vec3 eye);
    // Queues the trains placed by Submit that the picture needs.
    void SubmitTrains(RenderQueue& queue, const ShadowReach& reach);
    // The closest robot, room or building along `ray` in the last frame.
    [[nodiscard]] std::optional<Pick> PickAt(const Ray& ray) const;
    // Where a robot was drawn in the last frame; nothing when it was not
    // drawn, being inside a building that is not open.
    [[nodiscard]] std::optional<glm::vec3> DrawnRobotPosition(
        sim::EntityId robot) const;

    [[nodiscard]] const sim::City& City() const noexcept { return city_; }
    // Takes on rooms that opened, closed or changed hands, and the projects
    // (a building a Demolish project names is drawn as a scaffold, task S7).
    void UpdateCity(const sim::City& city,
                    const std::shared_ptr<const std::vector<sim::Project>>& projects);
    [[nodiscard]] const sim::Metro& Transit() const noexcept { return metro_; }
    // The middle of a station's platforms, up on the deck; the street there
    // while it has none.
    [[nodiscard]] glm::vec3 StationPosition(std::uint32_t station) const;
    // Where train `train` of line `line` is drawn at `renderTick`: its middle.
    [[nodiscard]] std::optional<glm::vec3> TrainPosition(std::uint32_t line, std::uint32_t train,
                                                         double renderTick) const;
    [[nodiscard]] const sim::RoomIndex& Rooms() const noexcept {
        return rooms_;
    }
    [[nodiscard]] std::uint32_t Floors(sim::EntityId building) const;
    // Middle of a floor of a building, for the camera to look at.
    [[nodiscard]] glm::vec3 FloorCenter(sim::EntityId building,
                                        std::uint32_t floor) const;
    [[nodiscard]] glm::vec3 Center() const noexcept { return center_; }
    [[nodiscard]] float Extent() const noexcept { return extent_; }

    // The shape a building is drawn from: where it stands, how tall, which
    // way it faces. Public rather than private because the helpers of
    // CityViewInternal.hpp - shared by the City*.cpp files that implement
    // the view - take it (task X, step X6a1).
    // REQ-168
    struct BuildingShape {
        glm::vec3 center;  // On the ground.
        float height{};
        std::uint32_t floors{};
        // Half the building's lot, in world units: the pick box and the
        // batching's owner check read them (task S4a: buildings stand on
        // their own lots, parks keep the old size).
        float halfWidth{};
        float halfDepth{};
        // The facing of the building, the quarter turns about +y of task X's
        // decision 6: 0 the front toward +z (the plans unturned), 1 toward
        // +x, 2 toward -z, 3 toward -x. Buildings face their street.
        std::uint8_t facing{0};
        // Drawn as a scaffold of floor slabs, not a finished block: the
        // building's project is still raising floors (task D).
        bool scaffold{false};
    };

private:
    friend struct BuildingTrial;  // REQ-285: tools/building_trial
    using StaticItem = StaticCopy;
    struct Box {
        glm::vec3 minimum;
        glm::vec3 maximum;
    };
    struct NeonSign {
        glm::vec3 position;
        glm::vec3 color;
        sim::EntityId building;
        // The ground-floor unit whose sign it lights, or none for a
        // building's own sign. The room's id, not its place in `unitSigns_`,
        // so adding and removing a building's signs cannot shift it.
        sim::EntityId unit{};
        // Whether a point light of the scene already stands for it.
        bool lit{false};
    };
    struct Neon {
        std::size_t lightIndex;
        glm::vec3 color;
        sim::EntityId building;
        glm::vec3 position;
        sim::EntityId unit{};
        // Its building was removed: the light stays in the scene, dark and
        // out of sight, until a new sign takes it over.
        bool retired{false};
    };
    // A ground-floor unit's sign over its door.
    struct UnitSign {
        sim::EntityId room;
        glm::vec3 panel;
        float width{};
        glm::vec3 light;
    };
    struct Marker {
        sim::EntityId id;
        glm::vec3 position;
        float radius;
    };
    struct Tile {
        sim::EntityId room;
        Box box;
    };
    // A lamp of the open floor that is switched on.
    struct LitLamp {
        glm::vec3 position;
        glm::vec3 color;
    };
    using WalkPoint = mechapunk::WalkPoint;
    using Walk = std::vector<WalkPoint>;
    // The ways out of a room to the pavement in front of its building.
    struct RoomWays {
        bool home{false};
        std::size_t staffSpots{0};  // The last ones, for staff.
        std::vector<Walk> fromSpot;
        Walk fromDoor;  // For a room without spots.
    };
    // Where a robot is this frame; inside a building, on which floor.
    struct Placement {
        glm::vec3 position;
        glm::vec3 direction;
        sim::EntityId building;  // None outdoors.
        std::uint32_t floor{};
        // Boarding or riding a train: drawn life size, standing once aboard -
        // or sitting, on a seat or in the cab (task T, step T4).
        bool aboard{false};
        bool riding{false};
        bool seated{false};
    };
    // Where a train is: the middle of its two cars on the track, and the
    // way it faces. Namespace types shared with the route code.
    using CarPose = mechapunk::CarPose;
    using TrainPose = mechapunk::TrainPose;

    [[nodiscard]] glm::vec3 NodePosition(sim::NodeId node) const;
    // Intersections walked through between two buildings' doors.
    const std::vector<glm::vec3>& Route(sim::EntityId from, sim::EntityId to);
    // The intersections walked through between two street nodes (a route
    // step's street leg, task O), planned once per pair of nodes.
    const std::vector<glm::vec3>& NodesBetween(sim::NodeId from, sim::NodeId to);
    // A line's frame: its first station's deck, the way it runs and the
    // way across it, and how far (meters, negative) back to the city's edge.
    struct LineFrame {
        glm::vec3 origin;
        glm::vec3 along;
        glm::vec3 across;
        float edge{};
    };
    using Stairs = mechapunk::Stairs;
    [[nodiscard]] LineFrame FrameOf(std::uint32_t line) const;
    // A point `meters` along a line and `across` meters to its side.
    [[nodiscard]] glm::vec3 LinePoint(const LineFrame& frame, float meters,
                                      float across) const;
    // A platform of the guideway: its middle on its track's top, the way
    // along it, and the way out from the track to it.
    using PlatformFrame = mechapunk::PlatformFrame;
    [[nodiscard]] PlatformFrame PlatformFrameOf(std::uint32_t platform) const;
    // The stairs at one end of a platform (end -1 or +1 along it).
    [[nodiscard]] Stairs StairsOf(std::uint32_t platform, float end) const;
    // The end of a platform whose stairs come down nearer a point.
    [[nodiscard]] float NearerEnd(std::uint32_t platform, glm::vec3 point) const;
    // Where a robot waits for its train on a platform.
    [[nodiscard]] glm::vec3 PlatformSpot(sim::EntityId robot, std::uint32_t platform) const;
    // The platform of a leg's boarding stop, or of the stop it leaves at.
    [[nodiscard]] std::uint32_t PlatformOf(const sim::Leg& leg, bool boarding) const;
    // A depot siding's offset across its line.
    [[nodiscard]] static float SidingOffset(const sim::MetroLine& line,
                                            std::uint32_t train);
    // Where a train of the timetable is drawn.
    [[nodiscard]] TrainPose TrainPoseOf(const sim::TrainState& train) const;
    // A box turned to run from one point to another.
    void AddStaticBeam(glm::vec3 from, glm::vec3 to, float width, float height,
                       glm::vec3 color);
    // The guideway as track: decks, rails, columns and bumpers, one beam
    // between samples every 2 m of each segment (CityTracks.cpp).
    void AddGuideway();
    // A car's pose `offsetMeters` along a running train's cycle.
    [[nodiscard]] CarPose CarOnCycle(const sim::TrainState& train, float offsetMeters) const;
    // Track pieces in a line's frame: meters along it, across it to its side.
    void AddTrackSlab(const LineFrame& frame, float from, float to, float acrossFrom,
                      float acrossTo, float bottom, float top, glm::vec3 color,
                      bool glows = false);
    void AddRails(const LineFrame& frame, float from, float to, float across);
    void AddSwitchRails(const LineFrame& frame, float fromMeters, float fromAcross,
                        float toMeters, float toAcross);
    void AddBumper(const LineFrame& frame, float meters, float across, float facing);
    // Rails, or a deck with rails, between two points at a deck's height.
    void AddRailsBetween(glm::vec3 from, glm::vec3 to);
    void AddTrackBetween(glm::vec3 from, glm::vec3 to, bool rails = true);
    // A line's depot in a shed on the roof of its depot building: a building on
    // the line's street whose rooms are all crew rooms (CityDepots.cpp). The
    // sidings run across the line on the building's side of it (acrossSign),
    // and a curve off the up track turns into them past the station or before
    // it (alongSign). Meters along the line from its first station.
    struct Depot {
        std::uint64_t building{};
        float alongSign{1.0F};
        float acrossSign{1.0F};
        float lead{};                 // The track from the curve to the throat.
        std::vector<float> sidings;   // One per train.
    };
    // The roof depot of a line in its depot building (sim::LineDepots).
    [[nodiscard]] std::optional<Depot> FindDepot(std::uint32_t line, sim::EntityId depot) const;
    // Whether a line has gained, lost or changed its depot building since the
    // metro was drawn.
    [[nodiscard]] bool DepotsMoved() const;
    // Meters along the line where the curve into a roof depot leaves the up track.
    [[nodiscard]] static float DepotJunction(const Depot& depot);
    // A point of the curve into a roof depot, t from 0 (on the up track) to 1.
    [[nodiscard]] glm::vec3 DepotCurvePoint(const LineFrame& frame, const Depot& depot,
                                            float t, float outward = 0.0F) const;
    // A train's way from its parked place to the first platform, on the up track.
    [[nodiscard]] std::vector<glm::vec3> DepotWay(std::uint32_t line, std::uint32_t train) const;
    // A line's depot: on its building's roof, or beyond the city's edge.
    void AddDepot(std::uint32_t index, const LineFrame& lineFrame);
    // For a line whose depot track the simulation laid: a frame on the depot's
    // own street (its middle at the lead, across pointing out to the shed) and
    // the depot measured in it, read off the laid track.
    [[nodiscard]] std::optional<std::pair<LineFrame, Depot>> LaidDepot(std::uint32_t line) const;
    // The whole metro, lines and stations, as batches of its own: drawn again
    // whenever stations open, the grid grows or a depot is built.
    void DrawMetro();
    // A box that never moves; `glows` makes it shine with its own color.
    void AddStaticBox(glm::vec3 minimum, glm::vec3 maximum, glm::vec3 color,
                      bool glows = false);
    // The material of a prop part, glowing for neon, bulbs and screens.
    [[nodiscard]] std::shared_ptr<const Material> PartMaterial(const PropPart& part,
                                                               glm::vec3 tint) const;
    // A rider's place in the train, and the door it uses, given the side
    // of the train it comes from (+1 right, -1 left).
    [[nodiscard]] glm::vec3 PlaceAboard(sim::EntityId robot,
                                        const TrainPose& train) const;
    [[nodiscard]] std::pair<glm::vec3, glm::vec3> DoorFor(
        sim::EntityId robot, const TrainPose& train, glm::vec3 from) const;
    // Every train of the timetable, for SubmitTrains to draw.
    void PlaceTrains(double renderTick);
    // Intersections walked through from a building to a station.
    const std::vector<glm::vec3>& StationRoute(sim::EntityId building,
                                               std::uint32_t station);
    void AddStations();
    // The glass roofs over the platforms' canopies, drawn every frame over
    // the metro's batches (CityStationRoofs.cpp).
    void SubmitStationRoofs(RenderQueue& queue) const;
    // A metro driver's shift: crew room to its line's first platform, into
    // the cab, driving until its last stop there before the shift ends, then
    // back. Planned once per shift; nothing when it has no train.
    struct DriverPlan {
        std::uint32_t line{};
        std::uint32_t station{};
        std::uint32_t platform{};  // Its first stop's: the first station, up track.
        sim::EntityId room;
        sim::EntityId building;
        double leaves{};      // Out of the crew room.
        double onPlatform{};  // Waiting for the doors to open.
        sim::DriverRun run;
        double back{};        // In the crew room again.
        // Takes its train out of the shed then (the day's first run), and puts
        // it away, standing in its siding, then (the last); -1 for neither.
        double fromShed{-1.0};
        double intoShed{-1.0};
    };
    struct CachedDriverPlan {
        double clockIn{};
        std::uint32_t rank{};
        std::optional<DriverPlan> plan;
    };
    // The line a crew room's depot serves.
    [[nodiscard]] std::optional<std::uint32_t> CrewLineOf(sim::EntityId crewRoom) const;
    [[nodiscard]] std::optional<DriverPlan> PlanDriver(const RobotFrame& robot) const;
    // Whether a driver on shift is out of its crew room.
    [[nodiscard]] bool DriverAway(const RobotFrame& robot, double renderTick) const;
    // Where the driver of a train stands: its driving end.
    [[nodiscard]] glm::vec3 CabOf(std::uint32_t line, const sim::TrainState& state) const;
    // A driver's place while out of the crew room; nothing while in it.
    [[nodiscard]] std::optional<Placement> DriverPlacement(const RobotFrame& robot,
                                                           double renderTick);
    // Along walk_ from start to end, at renderTick.
    [[nodiscard]] std::optional<Placement> FollowWalk(const RobotFrame& robot, double start,
                                                      double end, double renderTick,
                                                      bool boarding) const;
    // Where a walking robot is, following the steps it saved when it set off
    // (task O, step O3c2c): the step under way at `renderTick`, its points,
    // and the robot's place along them. Nothing while its route is empty.
    [[nodiscard]] std::optional<Placement> FollowRoute(const RobotFrame& robot,
                                                        double renderTick);
    // Position along the walk and the direction of travel.
    [[nodiscard]] std::optional<Placement> RobotPosition(const RobotFrame& robot,
                                                         double renderTick);
    // The ways out of a room, made once; nothing for an unknown room.
    const RoomWays* WaysOf(sim::EntityId room);
    // The spot a robot takes in `room`, which has `count` spots, at
    // `tick`: at home the bed by night and the sofa by day, elsewhere the
    // one it was given in that room on the open floor, else its favourite.
    [[nodiscard]] bool UnitIsVenue(sim::EntityId room) const;
    [[nodiscard]] glm::vec3 UnitColor(sim::EntityId room) const;
    void SubmitUnitSigns(RenderQueue& queue) const;
    // Numbers flatmates 0, 1, 2 by id for the frame, for their beds and seats.
    void IndexResidents(const WorldFrame& frame);
    // Staff working in the room take its last staffSpots spots; guests the
    // others.
    [[nodiscard]] std::size_t SpotFor(sim::EntityId robot, sim::EntityId room,
                                      bool home, std::size_t count, double tick,
                                      std::size_t staffSpots, bool staff) const;
    // The spots, first to last (exclusive), for staff or for guests.
    [[nodiscard]] static std::pair<std::size_t, std::size_t> SpotRange(std::size_t count,
                                                                       std::size_t staffSpots,
                                                                       bool staff);
    // Gives the robots in or walking to `rooms` a spot each, in order of
    // arrival, so nobody shares one while another is free. A robot keeps its
    // spot from frame to frame, and a robot walking out keeps the one it left
    // from.
    void AssignSpots(const WorldFrame& frame, const std::vector<RoomPlan>& rooms);
    // The rooms of a floor of a building, read off its re-plan (`ReplanOf`)
    // and cached; nothing for a building gone from the city.
    const std::vector<RoomPlan>& RoomsOn(sim::EntityId building, std::uint32_t floor);
    // The re-plan of a building: the open interior's, pieces and all, when it
    // is the open one; else its plans alone, cached while its height and its
    // recorded demands stay (task S6, step S6f).
    const InteriorReplan& ReplanOf(const sim::Building& building);
    // Re-plans the open building when it is new, or its height or recorded
    // demands changed, dropping the rooms and ways read off the old plans.
    void OpenInteriorOf(const sim::Building& building);
    // Converts floor-plan meters to world units for a building and floor.
    [[nodiscard]] glm::vec3 ToWorld(const BuildingShape& shape,
                                    std::uint32_t floor, glm::vec3 meters) const;
    // Calls `part` with the transform of every part of `model` placed at
    // `origin`, turned by `yawDegrees` and tipped by `tiltDegrees`.
    static void ForEachPart(
        const PropModel& model, glm::vec3 origin, float yawDegrees,
        float tiltDegrees, float scale,
        const std::function<void(const PropPart&, const Transform&)>& part);
    void SubmitModel(RenderQueue& queue, const PropModel& model,
                     glm::vec3 origin, float yawDegrees, float tiltDegrees,
                     glm::vec3 tint, float scale);
    // Adds a model that never moves, such as a street lamp, to the statics.
    void AddStaticModel(const PropModel& model, glm::vec3 origin,
                        float yawDegrees);
    // Lamps along the edges from `firstEdge` on (a grown city adds only the new ones).
    void AddStreetLamps(std::size_t firstEdge = 0);
    // Draws the streets and lamps a grown city added and a ground as wide as
    // the city now is; the parks and the metro are redrawn whole by UpdateCity.
    void AddGrownStreets(std::size_t firstEdge);
    // Batches drawn apart from the others, so each can be replaced whole: the
    // ground, each square of parks and the metro. Keys no entity id reaches.
    static constexpr std::uint64_t kGroundBatch = ~std::uint64_t{0};
    static constexpr std::uint64_t kMetroBatch = ~std::uint64_t{0} - 2;
    void BatchApart(std::uint64_t key, const std::function<void()>& draw);
    void DrawGround();
    void DrawParks();
    ParkPlan parks_;
    // Grass, trees and benches on a park's lot (task X, step X6b2).
    // REQ-168
    void AddPark(sim::LandRect lot, sim::Pcg32& random);
    void SubmitBox(RenderQueue& queue, glm::vec3 minimum, glm::vec3 maximum,
                   glm::vec3 color, bool glass);
    void SubmitInterior(RenderQueue& queue, const WorldFrame& frame,
                        double renderTick, const Selection& selection);
    // Robots on the open floor, in id order per room: their spots and their
    // walk between sofa and bed at bedtime (CityRobots.cpp).
    void SubmitFloorRobots(RenderQueue& queue, const WorldFrame& frame,
                           double renderTick, const Selection& selection,
                           const BuildingShape& shape, std::uint32_t floor,
                           const std::vector<RoomPlan>& rooms);
    // The open floor's lamps: a grid over each unit's rect and along its
    // corridor, lit as the venue, apartment or work rules allow
    // (CityInteriorsLights.cpp).
    void SubmitInteriorLamps(const WorldFrame& frame, double renderTick,
                             const BuildingShape& shape, std::uint32_t floor,
                             const sim::Building* building);
    // The outside of finished buildings from the building kit (task S, step
    // S2; CityMassing.cpp): planned together (KitPlans.hpp), then added, a draw
    // per mesh and material of each building (REQ-286).
    void PrepareKits(std::span<const sim::Building* const> buildings);
    KitPlans kitPlans_;
    void AddKit(const sim::Building& building, const BuildingShape& shape);
    // The ornaments' meshes, loaded once, on the first building drawn.
    void LoadKitMeshes();
    // The thin slab of every standing floor of a building going up, on the
    // building's lot (task S4a).
    void AddScaffold(std::uint32_t floors, glm::vec3 center,
                     std::uint32_t lotWidth, std::uint32_t lotDepth,
                     std::uint8_t facing);
    // Groups statics_ into batches by building, or for the rest by area,
    // mesh and material.
    void BuildStaticBatches();
    // Draws one building the view has not drawn yet (raised by a project, or
    // being demolished): its block or scaffold, facade and signs, batched
    // under the building. `site` is whether it is drawn as a scaffold.
    void AddBuilding(const sim::Building& building, bool site);
    // Drops every static and sign of a building the view drew and the
    // simulation no longer has.
    void RemoveBuilding(sim::EntityId building);
    // Appends the items just pushed into statics_ as batches owned by
    // `building`. statics_ is empty outside the constructor and one AddBuilding.
    void BatchStaticsFor(std::uint64_t building);

    sim::City city_;
    sim::RoomIndex rooms_;
    sim::RoutePlanner routes_;
    sim::Metro metro_;
    std::unordered_map<std::uint64_t, std::size_t> residentIndex_;
    sim::Tick residentsTick_{};
    RenderAssets& assets_;
    // The city seed: each park's decoration is drawn from it and the plot.
    std::uint64_t seed_{};
    // What the boot prepared (task AH4), nullptr when nothing was: the
    // kit's, the parts' and the trains' meshes ask its model store first.
    // Outlives the view: the Game holds the BootAssets it points at.
    const BootAssets* prepared_{nullptr};
    std::vector<StaticItem> statics_;
    // Statics drawn as batches, made once by BuildStaticBatches. A batch
    // of a building's outside (its block, windows and signs) is skipped
    // while the building is open; `building` is 0 for the rest.
    struct StaticBatch {
        std::uint64_t building;
        MeshBatch batch;
    };
    std::vector<StaticBatch> staticBatches_;
    // The open building's cutaway (task S6, step S6b): the re-plan of its
    // interior, rebuilt while it stays open only when the building, its
    // height or its recorded demands change, and the batches of one floor of
    // it, rebuilt when the floor changes or the re-plan is. Dropped when no
    // building is open.
    struct OpenInterior {
        std::uint64_t building{};
        std::uint32_t floors{};
        std::size_t demandCount{};
        InteriorReplan replan;
        std::uint32_t floor{};
        std::vector<MeshBatch> batches;
        std::vector<KitPiece> massing;
    };
    std::optional<OpenInterior> interior_;
    BuildingBatches buildings_;  // The finished buildings (REQ-286).
    TrackCells tracks_;          // Viaducts and rails (REQ-290).
    TrainModels trains_;
    ModelSet<InfraPiece, kInfraPieces> infraMeshes_;
    void AddInfra(const InfraItem& item);  // A static infrastructure model.
    std::vector<LabVertex> navLines_;
    void AddNavigation(sim::EntityId building, std::uint32_t floor);
    // The navigation lines of the metro trains' ways (CityNavigation.cpp).
    void AddTrainPaths();
    void AddNavigationWalk(const Walk& walk, glm::vec3 color);
    bool kitLoaded_{false};
    KitMeshes kitMeshBounds_;
    std::array<std::unique_ptr<Mesh>, kOrnaments> kitMeshes_{};
    std::array<std::unique_ptr<Mesh>, kOrnaments> kitAccents_{};
    std::array<std::unique_ptr<Mesh>, kOrnaments> kitSofts_{};
    std::map<std::uint64_t, BuildingShape> shapes_;
    std::map<std::pair<std::uint64_t, std::uint32_t>, std::vector<RoomPlan>> floorRooms_;
    // The plans of buildings not open, for their rooms' ways: re-planned
    // without pieces, kept while the height and the recorded demands stay.
    struct ClosedReplan {
        std::uint32_t floors{};
        std::size_t demandCount{};
        InteriorReplan replan;
    };
    std::map<std::uint64_t, ClosedReplan> replans_;
    // The world's projects of the last frame, sorted by building: a rising
    // site re-plans at its target height.
    std::shared_ptr<const std::vector<sim::Project>> projects_;
    std::map<std::pair<std::uint64_t, std::uint64_t>, std::vector<glm::vec3>>
        routeCache_;
    // Per pair of street nodes: the intersections walked between them.
    std::map<std::pair<std::uint32_t, std::uint32_t>, std::vector<glm::vec3>>
        nodeRoutes_;
    std::map<std::pair<std::uint64_t, std::uint32_t>, std::vector<glm::vec3>>
        stationRoutes_;
    std::map<std::uint64_t, RoomWays> roomWays_;
    // Spots of robots in, heading to or just leaving the rooms of the open
    // floor, by robot. A robot keeps its spot while it stays, and starts
    // its walk out from it.
    struct AssignedSpot {
        sim::EntityId room;
        std::size_t spot{};
    };
    std::unordered_map<std::uint64_t, AssignedSpot> assignedSpots_;
    Walk walk_;  // Scratch for RobotPosition.
    // Metro drivers on shift, by id: the rank of their train in its line,
    // rebuilt each frame before robots are drawn.
    std::unordered_map<std::uint64_t, std::uint32_t> driverRank_;
    mutable std::unordered_map<std::uint64_t, std::uint32_t> crewLines_;  // Crew room to line.
    // Per line as last drawn: its roof depot, or none for a shed beyond the edge.
    std::vector<std::optional<Depot>> depots_;
    mutable std::unordered_map<std::uint64_t, CachedDriverPlan> driverPlans_;
    std::vector<NeonSign> neonSigns_;
    std::vector<UnitSign> unitSigns_;
    std::vector<Neon> neons_;
    // Bulbs of the street lamps, which shine straight down.
    std::vector<glm::vec3> streetLamps_;
    // Point lights reserved for the lamps of the open floor.
    std::size_t lampPoolStart_{};
    // How many of `streetLamps_` already have a spot light in the scene.
    std::size_t streetLampsLit_{0};
    std::vector<LitLamp> litLamps_;
    // Train lights this frame, lit from the pools starting here.
    std::vector<CarLights> trainBeams_;
    std::vector<glm::vec3> trainSaloons_;
    std::size_t trainBeamStart_{};
    std::size_t trainSaloonStart_{};
    glm::vec3 center_{0.0F};
    // The corners of the grid as drawn, to tell which plots a growth brings inside.
    glm::vec3 minimum_{0.0F};
    glm::vec3 maximum_{0.0F};
    float extent_{1.0F};
    // Where things were drawn in the last frame, for picking.
    std::vector<Marker> robotMarkers_;
    std::vector<Tile> roomTiles_;
    sim::EntityId openBuilding_;
    std::uint32_t openFloor_{};
};

}  // namespace mechapunk
