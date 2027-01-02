#include "CityView.hpp"
#include "LiftRide.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <map>
#include <numbers>
#include <optional>
#include <set>
#include <span>
#include <tuple>
#include <unordered_set>
#include <utility>
#include <vector>

#include <glm/common.hpp>
#include <glm/ext/matrix_transform.hpp>
#include <glm/geometric.hpp>
#include <glm/trigonometric.hpp>

#include "mechapunk/sim/GameTime.hpp"
#include "mechapunk/sim/Land.hpp"
#include "mechapunk/sim/Random.hpp"
#include "mechapunk/sim/Venues.hpp"
#include "mechapunk/sim/architect/BuildingPlan.hpp"

#include "CentreLook.hpp"
#include "CityViewInternal.hpp"
#include "FacadeLook.hpp"
#include "RobotCast.hpp"
#include "StationHall.hpp"
#include "Underground.hpp"

namespace mechapunk {
namespace {

constexpr float kWalkerPickRadius = 0.7F * kS;

constexpr vec3 kHabitatNeon{0.1F, 0.9F, 1.0F};

constexpr vec3 kWorkplaceNeon{1.0F, 0.2F, 0.8F};

// A venue building (a cinema, a theater; task S8d) glows amber.
// REQ-154
constexpr vec3 kVenueNeon{1.0F, 0.75F, 0.15F};
constexpr vec3 kCivicNeon{1.0F, 0.86F, 0.62F};

vec3 NeonOf(const sim::Building& building) {
    switch (building.kind) {
        case sim::BuildingKind::Habitat: return kHabitatNeon;
        case sim::BuildingKind::Venue: return kVenueNeon;
        case sim::BuildingKind::Civic: return kCivicNeon;
        case sim::BuildingKind::Workplace: break;
    }
    return kWorkplaceNeon;
}

constexpr vec3 kGlassColor{0.6F, 0.8F, 0.92F};

// A building whose project is still raising floors: its ground floor holds
// the site office, a room kind that exists only while the project is up
// (task D, step D3d closes it into an ordinary unit).
bool IsSite(const sim::Building& building) {
    for (const sim::Room& room : building.rooms) {
        if (room.kind == sim::RoomKind::SiteOffice) {
            return true;
        }
    }
    return false;
}

// True when a Demolish project names this building (task S7): the view draws
// it as the scaffold a site is, though a building coming down holds no site
// office room to say so. Projects are sorted by building id, so the lookup is
// a binary search, the way `IsUnderConstruction` (Construction.hpp) does it.
// How high it is drawn: the station's hall is one floor under a high vault, and
// the square is open ground, so its box hides nobody from the mouse.
float HeightOf(const sim::Building& building) {
    return building.style == sim::BuildingStyle::CentralStation ? kStationHeightMeters * kS
           : building.style == sim::BuildingStyle::Square       ? 0.2F * kS  // Its paving.
                                                                : static_cast<float>(building.floors) * CityView::kFloorHeight;
}

bool IsDemolishing(const std::shared_ptr<const std::vector<sim::Project>>& projects,
                   const sim::Building& building) {
    if (projects == nullptr) {
        return false;
    }
    const auto found =
        std::ranges::lower_bound(*projects, building.id, std::less{}, &sim::Project::building);
    return found != projects->end() && found->building == building.id &&
           found->kind == sim::ProjectKind::Demolish;
}

}  // namespace

// namespace

// Draws what a grown city added: the street slabs and their lamps, batched
// under building 0 as the constructor's streets are, and a ground as wide as
// the city now is. Parks and the metro are redrawn whole by UpdateCity.
void CityView::AddGrownStreets(std::size_t firstEdge) {
    vec3 minimum{0.0F};
    vec3 maximum{0.0F};
    for (const sim::CityNode& node : city_.nodes) {
        const vec3 position = NodePosition(node.id);
        minimum = glm::min(minimum, position);
        maximum = glm::max(maximum, position);
    }
    minimum_ = minimum;
    maximum_ = maximum;
    center_ = (minimum + maximum) * 0.5F;
    extent_ = std::max(maximum.x - minimum.x, maximum.z - minimum.z);
    DrawGround();
    for (const sim::CityEdge& edge : std::span{city_.edges}.subspan(firstEdge)) {
        if (MayBeDug(city_, edge)) {
            continue;  // Drawn with the ground (CityUnderground.cpp).
        }
        const vec3 from = NodePosition(edge.from);
        const vec3 to = NodePosition(edge.to);
        const vec3 span = glm::abs(to - from);
        statics_.push_back(
            {.mesh = assets_.cube.get(),
             .transform = {.position = (from + to) * 0.5F,
                           .rotationDegrees = vec3(0.0F),
                           .scale = {std::max(span.x, kStreetWidth), kStreetHeight,
                                     std::max(span.z, kStreetWidth)}},
             .material = assets_.road});
    }
    AddStreetLamps(firstEdge);
    BatchStaticsFor(0);
}

// Statics drawn by `draw` become batches of their own under `key`, replacing
// the ones drawn under it before; whatever statics_ held is kept for later.
void CityView::BatchApart(std::uint64_t key, const std::function<void()>& draw) {
    std::vector<StaticItem> kept = std::move(statics_);
    statics_.clear();
    std::erase_if(staticBatches_, [key](const StaticBatch& batch) { return batch.building == key; });
    draw();
    BatchStaticsFor(key);
    statics_ = std::move(kept);
}

// Parks on the free street front (task X, step X6b2), those of each square
// apart, so that only squares whose parks changed are drawn again.
// REQ-168
// REQ-289
void CityView::DrawParks() {
    for (const ParkPlan::Square& square : parks_.Update(city_)) {
        // No entity id has the highest bit.
        const std::uint64_t key = (std::uint64_t{1} << 63U) | (static_cast<std::uint64_t>(static_cast<std::uint16_t>(square.first)) << 16U) |
                                  static_cast<std::uint16_t>(square.second);
        BatchApart(key, [&] {
            for (const ParkLot& park : parks_.In(square)) {
                sim::Pcg32 random = sim::Pcg32::FromSeed(seed_, park.stream);
                AddPark(park.lot, random);
            }
        });
    }
}

CityView::CityView(const sim::City& city, std::uint64_t seed,
                   RenderAssets& assets, const BootAssets* prepared,
                   const std::function<void(std::size_t)>& progress)
    : city_(city), rooms_(city_), routes_(city_), metro_(city_), assets_(assets), seed_(seed),
      prepared_(prepared) {
    vec3 minimum{0.0F};
    vec3 maximum{0.0F};
    for (const sim::CityNode& node : city_.nodes) {
        const vec3 position = NodePosition(node.id);
        minimum = glm::min(minimum, position);
        maximum = glm::max(maximum, position);
    }
    minimum_ = minimum;
    maximum_ = maximum;
    center_ = (minimum + maximum) * 0.5F;
    extent_ = std::max(maximum.x - minimum.x, maximum.z - minimum.z);
    // The rooms behind the window panes are sized in the city's meters.
    if (assets_.windows != nullptr) {
        assets_.windows->SetUnitsPerMeter(kS);
    }
    assets_.palette->SetUnitsPerMeter(kS);

    DrawGround();

    for (const sim::CityEdge& edge : city_.edges) {
        if (MayBeDug(city_, edge)) {
            continue;
        }
        const vec3 from = NodePosition(edge.from);
        const vec3 to = NodePosition(edge.to);
        const vec3 span = glm::abs(to - from);
        statics_.push_back(
            {.mesh = assets_.cube.get(),
             .transform = {.position = (from + to) * 0.5F,
                           .rotationDegrees = vec3(0.0F),
                           .scale = {std::max(span.x, kStreetWidth),
                                     kStreetHeight,
                                     std::max(span.z, kStreetWidth)}},
             .material = assets_.road});
    }

    AddStreetLamps();

    // A building stands on its frontage's lot (task X): the middle of its
    // LotRect, facing its street. Every building has a frontage (task X,
    // step X7c3), so no corner rule remains to fall back on; the parks stand
    // on the free street front, not on the lots (task X, step X6b2).
    // REQ-124
    // REQ-168
    std::size_t planned = 0;
    for (std::size_t index = 0; index < city_.buildings.size(); ++index) {
        const sim::Building& building = city_.buildings[index];
        // Some at a time: all their pieces at once would take much memory.
        if (index == planned) {
            std::vector<const sim::Building*> next;
            for (; planned < std::min(index + 64, city_.buildings.size()); ++planned) {
                if (!IsSite(city_.buildings[planned])) {
                    next.push_back(&city_.buildings[planned]);
                }
            }
            PrepareKits(next);
        }
        const vec3 centerOnGround = LotCenterOnGround(city_, building, kS);
        const std::uint8_t facing = sim::FacingOf(city_, building.frontage);
        const float height = HeightOf(building);
        BuildingShape& shape = shapes_[building.id.value];
        shape = {.center = centerOnGround,
                 .height = height,
                 .floors = building.floors,
                 .halfWidth = static_cast<float>(building.lotWidth) * 0.5F * kS,
                 .halfDepth = static_cast<float>(building.lotDepth) * 0.5F * kS,
                 .facing = facing,
                 .scaffold = IsSite(building)};
        if (shape.scaffold) {
            // A site a saved city holds is a scaffold, as AddBuilding draws one,
            // batched with the building so that all of it - the poles and the
            // crane stand outside its footprint - goes when the site is done.
            BatchApart(building.id.value,
                       [&] { AddScaffold(building.floors, centerOnGround,
                                         building.lotWidth, building.lotDepth, facing); });
            continue;
        }
        AddKit(building, shape);
        if (progress) {
            progress(shapes_.size());
        }
        if (!HasKit(building.style)) {
            continue;
        }
        // The building's neon lights the street from high on its front (the
        // kit draws its signs); a sign per store at street level above its
        // door. The sign hangs on the wall that reaches the street, not in
        // the air beside a setback or between twin towers: its spot is the
        // plan's front edge, 2.5 m out from the lot, turned by the facing.
        const vec3 signSpot{0.0F, SignHeightMeters(PlanParamsOf(building)),
                            building.lotDepth * 0.5F + 2.5F};
        neonSigns_.push_back(
            {.position = ShapeToWorld(shape, signSpot),
             .color = NeonOf(building),
             .building = building.id});
    }
    // The metro after the buildings: a depot stands on its building's lot,
    // drawn from the shape the loop above made (task X, step X6b3).
    DrawMetro();
    // Free street front gets parks (task X, step X6b2).
    DrawParks();
    AddSquare();
    AddStation();
    BuildStaticBatches();
    AddClock();
}

float CityView::SidingOffset(const sim::MetroLine& line, std::uint32_t train) {
    return (static_cast<float>(train) - (static_cast<float>(line.trains - 1) * 0.5F)) *
           kSidingSpacing;
}

// namespace

bool CityView::UnitIsVenue(sim::EntityId room) const {
    const auto found = rooms_.Find(room);
    return found && KindHasNeonSign(found->room->kind);
}

vec3 CityView::UnitColor(sim::EntityId room) const {
    const auto found = rooms_.Find(room);
    return found && KindHasNeonSign(found->room->kind) ? StoreNeon(found->room->kind) : vec3(0.0F);
}

void CityView::UpdateCity(const sim::City& city,
                          const std::shared_ptr<const std::vector<sim::Project>>& projects) {
    // REQ-031
    // Rooms change all the time: their kinds, names, owners and sizes. The
    // index and every plan of a floor follow. Buildings appear when a
    // project raises one (task D) and disappear when a Demolish project takes
    // them (task S7): redraw those whose drawn shape no longer matches - new,
    // taller, scaffold turned finished - and drop any the simulation no
    // longer has.
    // Streets the city grew (task K, step K9): draw them before the buildings
    // that may stand on them.
    const bool grew = city.nodes.size() > city_.nodes.size();
    if (grew) {
        const std::size_t firstEdge = city_.edges.size();
        city_.nodes = city.nodes;
        city_.edges = city.edges;
        routes_ = sim::RoutePlanner(city_);
        routeCache_.clear();
        nodeRoutes_.clear();
        AddGrownStreets(firstEdge);
    }
    // Stations the metro opened (task K, step K11), track it laid to them (task
    // N, step N7c: a station can wait nights for its track), or a grid that grew
    // and moved the city's edge, where the depots stand: the whole metro is
    // drawn again, from the city's track as it now stands.
    if (grew || city.stations.size() != city_.stations.size() || city.lines != city_.lines ||
        city.guideway != city_.guideway) {
        city_.stations = city.stations;
        city_.guideway = city.guideway;
        city_.lines = city.lines;
        metro_ = sim::Metro(city_);
        stationRoutes_.clear();
        DrawMetro();
    }
    // Which buildings stand changed when a site starts or a demolition ends:
    // a new lot replaces the park it stands on, and a freed lot may become
    // a park again.
    const bool lotsChanged =
        !std::ranges::equal(city.buildings, city_.buildings, {},
                            &sim::Building::id, &sim::Building::id);
    city_.buildings = city.buildings;
    // A ring of streets brings new free street front, and the lots change as
    // buildings come and go: the parks follow the free land as it stands. A
    // park reads every building's frontage through LandOf (task X, step
    // X6b2), so the buildings are in place before the parks are drawn.
    if (grew || lotsChanged) {
        DrawParks();
    }
    rooms_ = sim::RoomIndex(city_);
    floorRooms_.clear();
    stepWays_.Clear();
    pace_.Clear();
    roomWays_.clear();
    liftWays_.clear();
    // The square's visitors stay where they are (REQ-311).
    const auto elsewhere = [this](const auto& entry) { return entry.second.room != squarePlan_.room; };
    std::erase_if(spots_.taken, elsewhere);
    std::erase_if(spots_.leaving, elsewhere);
    crewLines_.clear();
    driverPlans_.clear();
    std::vector<std::pair<const sim::Building*, bool>> changed;
    std::vector<const sim::Building*> finished;
    for (const sim::Building& building : city_.buildings) {
        // A scaffold for a site going up and for a building coming down: the
        // Demolish project names it, the site office room does not (task S7).
        const bool site = IsSite(building) || IsDemolishing(projects, building);
        const auto drawn = shapes_.find(building.id.value);
        if (drawn != shapes_.end() && drawn->second.floors == building.floors &&
            drawn->second.scaffold == site) {
            continue;
        }
        changed.emplace_back(&building, site);
        if (!site) {
            finished.push_back(&building);
        }
    }
    PrepareKits(finished);
    for (const auto& [building, site] : changed) {
        RemoveBuilding(building->id);
        AddBuilding(*building, site);
    }
    std::vector<std::uint64_t> gone;
    for (const auto& [id, shape] : shapes_) {
        if (city_.FindBuilding(sim::EntityId{id}) == nullptr) {
            gone.push_back(id);
        }
    }
    for (const std::uint64_t id : gone) {
        RemoveBuilding(sim::EntityId{id});
    }
    // A depot the Metro Authority raised: the line's trains move into its shed.
    if (DepotsMoved()) {
        DrawMetro();
    }
}

// REQ-289
void CityView::PrepareKits(std::span<const sim::Building* const> buildings) {
    if (!kitLoaded_) {
        LoadKitMeshes();
    }
    std::vector<KitSite> sites;
    for (const sim::Building* building : buildings) {
        sites.push_back({.building = building,
                         .placement = {.center = LotCenterOnGround(city_, *building, kS),
                                       .facing = sim::FacingOf(city_, building->frontage),
                                       .unitsPerMeter = kS}});
    }
    kitPlans_.Prepare(sites, kitMeshBounds_, assets_.facades != nullptr ? &assets_.facades->Tiles() : nullptr);
}

void CityView::AddBuilding(const sim::Building& building, const bool site) {
    // The building stands on its frontage's lot, the middle of its LotRect,
    // facing its street (task X). Every building has a frontage (task X,
    // step X7c3), so no corner rule remains to fall back on.
    const vec3 centerOnGround = LotCenterOnGround(city_, building, kS);
    const std::uint8_t facing = sim::FacingOf(city_, building.frontage);
    const float height = HeightOf(building);
    shapes_[building.id.value] = {.center = centerOnGround,
                                  .height = height,
                                  .floors = building.floors,
                                  .halfWidth = static_cast<float>(building.lotWidth) * 0.5F * kS,
                                  .halfDepth = static_cast<float>(building.lotDepth) * 0.5F * kS,
                                  .facing = facing,
                                  .scaffold = site};
    if (site) {
        // A building going up is a scaffold: one thin slab per finished
        // floor, no block, no facade and no signs until its project ends.
        AddScaffold(building.floors, centerOnGround, building.lotWidth,
                    building.lotDepth, facing);
        BatchStaticsFor(building.id.value);
        return;
    }
    const BuildingShape& shape = shapes_.at(building.id.value);
    AddKit(building, shape);
    if (!HasKit(building.style)) {
        return;
    }
    // The building's neon lights the street from high on its front (the
    // kit draws its signs): the spot is the plan's front edge, 2.5 m out
    // from the lot, turned by the facing.
    const vec3 signSpot{0.0F, SignHeightMeters(PlanParamsOf(building)),
                        building.lotDepth * 0.5F + 2.5F};
    neonSigns_.push_back(
        {.position = ShapeToWorld(shape, signSpot),
         .color = NeonOf(building),
         .building = building.id});
}

void CityView::RemoveBuilding(sim::EntityId building) {
    shapes_.erase(building.value);
    buildings_.Remove(building.value);
    std::erase_if(staticBatches_, [id = building.value](const StaticBatch& batch) {
        return batch.building == id;
    });
    RetireLights(neons_, building);
    std::erase_if(neonSigns_, [building](const NeonSign& sign) {
        return sign.building == building;
    });
    // A unit sign names its room; the room is gone with the building, so
    // either it still resolves to this building or it resolves to nothing.
    std::erase_if(unitSigns_, [this, building](const UnitSign& sign) {
        const auto room = rooms_.Find(sign.room);
        return !room || room->building->id == building;
    });
}

void CityView::IndexResidents(const WorldFrame& frame) {
    if (residentsTick_ == frame.tick && !residentIndex_.empty()) {
        return;
    }
    residentsTick_ = frame.tick;
    residentIndex_.clear();
    std::unordered_map<std::uint64_t, std::size_t> counts;
    // Frames list robots by id, so flatmates are numbered in id order.
    for (const RobotFrame& robot : frame.robots) {
        residentIndex_[robot.id.value] = counts[robot.apartment.value]++;
    }
}

void CityView::Submit(RenderQueue& queue, const WorldFrame& frame,
                      double renderTick, const Selection& selection,
                      float streetFigureScale, vec3 eye) {
    IndexResidents(frame);
    projects_ = frame.projects;
    lifts_ = frame.lifts;
    liftQueue_.NewFrame();
    SubmitUnitSigns(queue, selection.building);
    robotMarkers_.clear();
    selectedCar_ = SelectedCar(selection);
    selectedBox_ = selection.box;
    outline_.Clear();
    selectedRobot_ = selection.robot;
    drawnTick_ = renderTick;
    intercityTimes_ = frame.settings.intercity;
    roomTiles_.clear();
    litLamps_.clear();
    openBuilding_ = selection.building;
    openFloor_ = selection.floor;
    const auto open = shapes_.find(selection.building.value);
    std::uint32_t openFloor = 0;
    if (open != shapes_.end()) {
        openFloor = std::min(selection.floor, open->second.floors - 1);
        // The open building's re-plan first, so its rooms are read with the
        // furniture their spots stand on.
        if (const sim::Building* building = city_.FindBuilding(selection.building)) {
            OpenInteriorOf(*building);
        }
    } else {
        // No building open: the cutaway's re-plan and its batches go with it.
        interior_.reset();
    }
    // The rooms whose robots are to be seen: the open floor's and the square.
    std::vector<const RoomPlan*> seen;
    if (open != shapes_.end()) {
        for (const RoomPlan& room : RoomsOn(selection.building, openFloor)) {
            seen.push_back(&room);
        }
    }
    if (const RoomPlan* square = SquarePlan()) {
        seen.push_back(square);
    }
    const std::vector<const RobotFrame*> near = RobotsNear(frame.robots, seen, spots_);
    spots_ = AssignRoomSpots(near, seen, squarePlan_.room, spots_);
    GatherCrowd(frame, near, renderTick);
    navLines_.clear();
    if (showNavigation) {
        AddNavigation(selection.building, openFloor);
    }
    LookBelow(selection, renderTick);
    const std::uint64_t openedUp = OpenedUp(city_, selection.building).value;
    for (const StaticBatch& part : staticBatches_) {
        if (part.building == 0 || part.building != openedUp) {
            queue.SubmitOpaqueBatch(part.batch);
        }
    }
    buildings_.Submit(queue, eye, kS, selection.building.value);
    tracks_.Submit(queue, eye, kS);
    SubmitStationRoofs(queue);
    SubmitGroundGlass(queue);
    SubmitClock(queue, renderTick, selection.building);

    const float figureScale = kS * streetFigureScale;
    // Drivers on shift. Within a crew room (one per line) the drivers of a
    // shift, in id order, take that line's trains in train order, so each
    // shift's rank-th driver relieves the last's on the same train: ranked
    // among everyone on the shift, not only those clocked in, so a late
    // colleague never moves anyone to another train.
    driverRank_.clear();
    std::map<std::pair<std::uint64_t, std::uint32_t>, std::vector<sim::EntityId>> crews;
    const sim::StaffRules* crewStaff = sim::FindStaffRules(sim::RoomKind::CrewRoom);
    for (const RobotFrame& robot : frame.robots) {
        if (!robot.workspace.IsValid() || CrewLineOf(robot.workspace) == std::nullopt) {
            continue;
        }
        crews[{robot.workspace.value, sim::ShiftSlot(robot.id, *crewStaff)}].push_back(robot.id);
    }
    std::unordered_map<std::uint64_t, std::uint32_t> rankOf;
    for (auto& [crew, drivers] : crews) {
        std::ranges::sort(drivers);
        for (std::size_t rank = 0; rank < drivers.size(); ++rank) {
            rankOf[drivers[rank].value] = static_cast<std::uint32_t>(rank);
        }
    }
    for (const RobotFrame& robot : frame.robots) {
        if (robot.activity == sim::RobotActivity::Working && robot.location == robot.workspace &&
            rankOf.contains(robot.id.value)) {
            driverRank_[robot.id.value] = rankOf.at(robot.id.value);
        }
    }
    pace_.NewPicture(renderTick, selection.building, openFloor);
    // A robot nearer than this is more than a few pixels high.
    const float close = 250.0F * kS * std::max(1.0F, streetFigureScale);
    // Whether it, or its shadow, can be on the picture.
    const auto sight = [&](const vec3& at) {
        const float around = 3.0F * figureScale;
        return !robotReach || robotReach->Needs({.min = at - vec3{around, 0.0F, around}, .max = at + vec3{around}});
    };
    for (const RobotFrame& robot : frame.robots) {
        // Drivers on shift are drawn too, although they are not walking.
        const bool driver = driverRank_.contains(robot.id.value);
        if (!driver &&
            (robot.activity != sim::RobotActivity::Walking ||
             !robot.from.IsValid())) {
            continue;
        }
        // Near and in sight it is placed now; else every few pictures, and
        // carried on in between. REQ-363
        const bool chosen = driver || robot.id == selection.robot || showNavigation;
        const RobotPace::Seen* known = chosen || pace_.Due(robot.id) ? nullptr : pace_.Recall(robot.id);
        const sim::RouteStep* step = robot.route != nullptr ? sim::StepAt(*robot.route, renderTick) : nullptr;
        // At a lift's doors or in its car, in a building that is not open.
        if (!chosen && step != nullptr && step->kind == sim::StepKind::Elevator && step->building != selection.building &&
            lifts_ != nullptr &&
            renderTick >= std::min(LiftApproachOf(*step, lifts_->rules).settled, LiftRideAt(*step, renderTick, *lifts_).opens)) {
            continue;
        }
        // Placed anew: one on another step by now, and one inside the open
        // building, as a place before a lift is held only while it is asked for.
        if (known != nullptr && (step == nullptr || known->since != step->starts ||
                                 (!known->gone && known->placed.building.IsValid()))) {
            known = nullptr;
        }
        if (known != nullptr && known->gone) {
            continue;
        }
        std::optional<Placement> placed;
        if (known != nullptr) {
            placed = pace_.Carried(*known);
            if (!sight(placed->position)) {
                continue;
            }
            if (glm::distance(placed->position, eye) < close) {
                placed = RobotPosition(robot, renderTick);
                known = nullptr;
            }
        } else {
            placed = RobotPosition(robot, renderTick);
        }
        // On the train, or inside a building where it cannot be seen.
        const bool indoors = placed && placed->building.IsValid();
        const bool gone = !placed || (indoors && (placed->building != selection.building || placed->floor != openFloor));
        // One on another floor of the open building is asked for at the next
        // picture too: its place before a lift is held.
        const bool here = indoors && placed->building == selection.building;
        if (known == nullptr) {
            const bool steady = step != nullptr && (step->kind == sim::StepKind::Street || step->kind == sim::StepKind::StationStairs ||
                                                    step->kind == sim::StepKind::Wait || step->kind == sim::StepKind::Transfer);
            pace_.Note(robot.id, gone && !here ? nullptr : &*placed, !here && steady, step != nullptr ? step->starts : 0.0);
        }
        if (gone || (!chosen && !sight(placed->position))) {
            continue;
        }
        if (showNavigation) {
            AddNavigationWalk(walk_, robot.id == selection.robot ? vec3(1.0F) : vec3{0.2F, 1.0F, 0.4F});
        }
        const vec3 position = placed->position;
        const vec3 direction = placed->direction;
        // REQ-315
        if (robot.id == selection.robot) {
            followedBelow_ = position.y < -1.0F * kS;
        } else if (!SeenBelow(underground_, position, belowOpen_)) {
            continue;
        }
        // Indoors and on trains at life size; in the street larger, so that
        // robots stay visible from afar.
        // So they do below ground, where a larger one would stand out of the street.
        const float scale = indoors || placed->aboard || position.y < -0.05F * kS ? kS : figureScale;
        const bool selected = robot.id == selection.robot;
        const float yaw = glm::degrees(std::atan2(direction.x, direction.z));
        // REQ-282
        const RobotAct act = ActOnTheWay(placed->seated, placed->riding, placed->speed, placed->climb);
        if (cast != nullptr) {
            RobotOutfit outfit = OutfitOf(robot);
            if (step != nullptr && act == RobotAct::Standing && lifts_ != nullptr) {
                outfit.task = RobotTask::Idle;  // Until then. REQ-368
                outfit.leavesAt = WaitsUntil(*step, renderTick, *lifts_);
            }
            cast->Add(robot.id.value, act, position, yaw, scale, selected, outfit, placed->steps);
        }
        robotMarkers_.push_back(
            {.id = robot.id,
             .position = position + vec3{0.0F, 1.0F * scale, 0.0F},
             .radius = kWalkerPickRadius * (scale / kS)});
    }
    SubmitSquareRobots(near, renderTick, selection);
    PlaceTrains(renderTick);
    SubmitIntercity(queue, frame, cast, renderTick);
    const RobotFrame* selected = SimulationHost::FindRobot(frame, selection.robot);
    selectedSpeed_ = selected != nullptr ? SpeedOf(*selected, renderTick)
                     : selectedCar_      ? SpeedOf(*selectedCar_, renderTick)
                                         : 0.0;
    if (open != shapes_.end()) {
        SubmitInterior(queue, frame, renderTick, selection, eye);
    }
    // REQ-347
    if (cast != nullptr) {
        constexpr float kBagSeenMeters = 120.0F;
        for (const CarriedBag& bag : cast->Bags()) {
            if (glm::distance(bag.position, eye) < kBagSeenMeters * bag.scale) {
                SubmitOrnament(queue, Ornament::ShoppingBag,
                               {.position = bag.position, .rotationDegrees = {0.0F, bag.yawDegrees, 0.0F}, .scale = vec3(bag.scale)},
                               {.color = kCardboard, .finish = Finish::Paper}, UpholsteryColor(Ornament::ShoppingBag, 0));
            }
        }
    }
}

std::uint32_t CityView::Floors(sim::EntityId building) const {
    const auto found = shapes_.find(building.value);
    return found != shapes_.end() ? found->second.floors : 0;
}

vec3 CityView::FloorCenter(sim::EntityId building, std::uint32_t floor) const {
    const auto found = shapes_.find(building.value);
    if (found == shapes_.end()) {
        return center_;
    }
    return found->second.center +
           vec3{0.0F, (static_cast<float>(floor) * kFloorHeight) + (1.0F * kS), 0.0F};
}

vec3 CityView::NodePosition(sim::NodeId node) const {
    const sim::CityNode& cityNode = city_.nodes.at(node.value);
    return {static_cast<float>(cityNode.x) * kUnitsPerMeter, 0.0F,
            static_cast<float>(cityNode.z) * kUnitsPerMeter};
}

const std::vector<vec3>& CityView::NodesBetween(sim::NodeId from, sim::NodeId to) {
    const auto key = std::make_pair(from.value, to.value);
    if (const auto cached = nodeRoutes_.find(key); cached != nodeRoutes_.end()) {
        return cached->second;
    }
    std::vector<vec3> points;
    for (const sim::NodeId node : routes_.Path(from, to)) {
        points.push_back(NodePosition(node));
    }
    return nodeRoutes_.emplace(key, std::move(points)).first->second;
}

const std::vector<vec3>& CityView::Route(sim::EntityId from, sim::EntityId to) {
    const auto key = std::make_pair(from.value, to.value);
    if (const auto cached = routeCache_.find(key); cached != routeCache_.end()) {
        return cached->second;
    }
    std::vector<vec3> points;
    const sim::Building* origin = city_.FindBuilding(from);
    const sim::Building* destination = city_.FindBuilding(to);
    // Inside one building the way runs along its front, not round the block.
    if (origin != nullptr && destination != nullptr && from != to) {
        points = NodesBetween(origin->entrance, destination->entrance);
    }
    return routeCache_.emplace(key, std::move(points)).first->second;
}

}  // namespace mechapunk
