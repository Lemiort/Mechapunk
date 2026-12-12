#include "CityView.hpp"

#include <algorithm>
#include <array>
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

#include "CityViewInternal.hpp"

namespace mechapunk {
namespace {

// The distance from an intersection to the center of a building beside it:
// half a street and half the lot, per axis toward the corner (task S4a).
vec2 LotOffset(const sim::Building& building) {
    return vec2{(kStreetWidth * 0.5F) +
                    (static_cast<float>(building.lotWidth) * 0.5F * kS),
                (kStreetWidth * 0.5F) +
                    (static_cast<float>(building.lotDepth) * 0.5F * kS)};
}

// The middle of a building's lot on the ground, in world units (task X,
// decision 4): the centre of the LotRect its frontage stands on, metres
// times kS.
vec3 LotCenterOnGround(const sim::City& city, const sim::Building& building) {
    const sim::LandRect lot = sim::LotRect(city, building.frontage,
                                           building.lotWidth, building.lotDepth);
    return vec3{(static_cast<float>(lot.x0 + lot.x1) * 0.5F) * kS, 0.0F,
                (static_cast<float>(lot.z0 + lot.z1) * 0.5F) * kS};
}

constexpr float kWalkerPickRadius = 0.7F * kS;

// Separate random stream so decoration never affects the simulation.
constexpr std::uint64_t kDecorationStream = 100;

// A park on the free street front (task X, step X6b2): a lot 16 m deep,
// back from the street like a building's lot, on a stretch of at least
// 16 m along the street, capped at 40 m.
constexpr std::uint32_t kParkDepthMeters = 16;
constexpr std::uint32_t kParkMinMeters = 16;
constexpr std::uint32_t kParkMaxMeters = 40;

constexpr vec3 kHabitatNeon{0.1F, 0.9F, 1.0F};

constexpr vec3 kWorkplaceNeon{1.0F, 0.2F, 0.8F};

// A venue building (a cinema, a theater; task S8d) glows amber.
constexpr vec3 kVenueNeon{1.0F, 0.75F, 0.15F};

vec3 NeonOf(const sim::Building& building) {
    switch (building.kind) {
        case sim::BuildingKind::Habitat: return kHabitatNeon;
        case sim::BuildingKind::Venue: return kVenueNeon;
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

// Quadrants around an intersection: (+x,+z), (-x,+z), (+x,-z), (-x,-z).
constexpr std::array<vec2, 4> kQuadrants{vec2{1.0F, 1.0F}, vec2{-1.0F, 1.0F},
                                         vec2{1.0F, -1.0F}, vec2{-1.0F, -1.0F}};

float Smoothstep(float edge0, float edge1, float value) {
    const float t = std::clamp((value - edge0) / (edge1 - edge0), 0.0F, 1.0F);
    return t * t * (3.0F - (2.0F * t));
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
        const vec3 from = NodePosition(edge.from);
        const vec3 to = NodePosition(edge.to);
        const vec3 span = glm::abs(to - from);
        statics_.push_back(
            {.mesh = assets_.cube.get(),
             .transform = {.position = (from + to) * 0.5F,
                           .rotationDegrees = vec3(0.0F),
                           .scale = {std::max(span.x, kStreetWidth), kStreetHeight,
                                     std::max(span.z, kStreetWidth)}},
             .material = assets_.street});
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

// One ground plane, under the whole city as it is now. A second plane under a
// grown city would lie in the same plane as the first and fight it for depth.
void CityView::DrawGround() {
    BatchApart(kGroundBatch, [this] {
        // 120 m past the outermost streets, under the metro depots too: one
        // beyond the city's edge stands up to 102 m past a line's first station
        // (CityDepots.cpp).
        const float groundSize = extent_ + (240.0F * kS);
        statics_.push_back({.mesh = assets_.plane.get(),
                            .transform = {.position = center_,
                                          .rotationDegrees = vec3(0.0F),
                                          .scale = {groundSize, 1.0F, groundSize}},
                            .material = assets_.ground});
    });
}

// Parks on the free street front (task X, step X6b2): on each side of each
// edge, every stretch of at least 16 m where a 16 m deep lot fits the free
// land gets a park on that rect, capped at 40 m with the next starting after
// the cap. Parks outside the grid's bounding box are skipped, as the corner
// parks were. Each park's trees come from its own stream, so a park keeps its
// look when others go.
void CityView::DrawParks() {
    BatchApart(kParksBatch, [this] {
        const sim::LandMap land = sim::LandOf(city_);
        const auto fits = [&](const sim::CityEdge& edge, std::int32_t side,
                              std::uint32_t offset, std::uint32_t width) {
            const sim::Frontage frontage{edge.from, edge.to, side, offset};
            return land.Fits(sim::LotRect(city_, frontage, width, kParkDepthMeters));
        };
        for (std::size_t i = 0; i < city_.edges.size(); ++i) {
            const sim::CityEdge& edge = city_.edges[i];
            for (const std::int32_t side : {1, -1}) {
                std::uint32_t offset = 0;
                while (offset + kParkMinMeters <= edge.lengthMeters) {
                    // A stretch starts where the smallest lot fits; it grows
                    // to the cap as far as the free land allows.
                    if (!fits(edge, side, offset, kParkMinMeters)) {
                        ++offset;
                        continue;
                    }
                    std::uint32_t width = kParkMinMeters;
                    while (width < kParkMaxMeters &&
                           offset + width + 1 <= edge.lengthMeters &&
                           fits(edge, side, offset, width + 1)) {
                        ++width;
                    }
                    const sim::LandRect lot = sim::LotRect(
                        city_, sim::Frontage{edge.from, edge.to, side, offset},
                        width, kParkDepthMeters);
                    const vec3 position{(static_cast<float>(lot.x0 + lot.x1)) * 0.5F * kS,
                                        0.0F,
                                        (static_cast<float>(lot.z0 + lot.z1)) * 0.5F * kS};
                    // A park outside the grid's bounding box gets none.
                    if (position.x > minimum_.x && position.z > minimum_.z &&
                        position.x < maximum_.x && position.z < maximum_.z) {
                        const std::uint64_t stream =
                            kDecorationStream + 1 +
                            (static_cast<std::uint64_t>(i) * 2 + (side > 0 ? 0 : 1)) * 4096 +
                            offset;
                        sim::Pcg32 random = sim::Pcg32::FromSeed(seed_, stream);
                        AddPark(lot, random);
                    }
                    offset += width;
                }
            }
        }
    });
}

CityView::CityView(const sim::City& city, std::uint64_t seed,
                   RenderAssets& assets)
    : city_(city), rooms_(city_), routes_(city_), metro_(city_), assets_(assets), seed_(seed) {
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

    DrawGround();

    for (const sim::CityEdge& edge : city_.edges) {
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
             .material = assets_.street});
    }

    AddStreetLamps();

    // A building stands on its frontage's lot (task X): the middle of its
    // LotRect, facing its street. One without a frontage keeps the corner
    // rule: the corners next to its entrance first. Which corners are left
    // free is saved state (`City::lots`), so the placement below only needs
    // to know how far along a node's buildings it has come; the parks stand
    // on the free street front, not on the plots (task X, step X6b2).
    std::map<std::uint32_t, std::uint32_t> usedSlots;
    for (const sim::Building& building : city_.buildings) {
        vec3 centerOnGround;
        std::uint8_t facing;
        if (building.frontage.IsSet()) {
            centerOnGround = LotCenterOnGround(city_, building);
            facing = sim::FacingOf(city_, building.frontage);
        } else {
            const std::uint32_t slot = usedSlots[building.entrance.value]++;
            const vec2 quadrant = kQuadrants.at(slot % kQuadrants.size());
            // A fifth building at one corner moves to the far side of the block.
            const float ring = slot < kQuadrants.size() ? 1.0F : 3.0F;
            const vec2 offset = LotOffset(building);
            centerOnGround =
                NodePosition(building.entrance) +
                vec3{quadrant.x * offset.x * ring, 0.0F,
                     quadrant.y * offset.y * ring};
            // The street is to the north (-z) when the building sits south
            // of its intersection: face it with the facing's quarter turn
            // (task X, decision 6).
            facing = static_cast<std::uint8_t>(quadrant.y > 0.0F ? 2 : 0);
        }
        const float height = static_cast<float>(building.floors) * kFloorHeight;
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
                                         building.lotWidth, building.lotDepth); });
            continue;
        }
        buildingBlocks_.emplace(building.id.value, KitItems(building, shape));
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
        // A sign over the door of each ground-floor unit, lit while it is a
        // venue; units open and close, so these are drawn every frame.
        std::vector<const sim::Room*> units;
        for (const sim::Room& room : building.rooms) {
            if (room.floor == 0) {
                units.push_back(&room);
            }
        }
        // The row of signs spans the lot's front, five meters in from its
        // west end, as the old fixed 21 m span did on the old 26 m lot.
        const float span = static_cast<float>(building.lotWidth) - 5.0F;
        const float unitWidth =
            span / static_cast<float>(std::max<std::size_t>(units.size(), 1));
        const float rowStart = -shape.halfWidth / kS + 5.0F;
        const float frontMeters = shape.halfDepth / kS;
        for (std::size_t index = 0; index < units.size(); ++index) {
            const float x = rowStart + (unitWidth * (static_cast<float>(index) + 0.5F));
            unitSigns_.push_back(
                {.room = units[index]->id,
                 .panel = ToWorld(shape, 0, {x, 2.6F, frontMeters + 0.075F}),
                 .width = std::min(unitWidth - 1.0F, 3.0F) * kS,
                 .light = ToWorld(shape, 0, {x, 2.9F, frontMeters + 2.0F})});
            neonSigns_.push_back({.position = unitSigns_.back().light,
                                  .color = vec3(0.0F),
                                  .building = building.id,
                                  .unit = units[index]->id});
        }
    }
    // The metro after the buildings: a depot stands on its building's lot,
    // drawn from the shape the loop above made (task X, step X6b3).
    DrawMetro();
    // Free street front gets parks (task X, step X6b2).
    DrawParks();
    BuildStaticBatches();
}

vec3 CityView::LinePoint(const LineFrame& frame, float meters, float across) const {
    return frame.origin + (frame.along * (meters * kS)) + (frame.across * (across * kS));
}

float CityView::SidingOffset(const sim::MetroLine& line, std::uint32_t train) {
    return (static_cast<float>(train) - (static_cast<float>(line.trains - 1) * 0.5F)) *
           kSidingSpacing;
}

// namespace

float CityView::DaylightAt(double minuteOfDay) {
    return Smoothstep(-0.1F, 0.25F, SunHeight(minuteOfDay));
}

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
    city_.buildings = city.buildings;
    // Plots taken by a project or added by a ring of streets: the parks follow.
    // A park reads every building's frontage through LandOf (task X, step
    // X6b2), so the buildings are in place before the parks are drawn.
    if (grew || city.lots != city_.lots) {
        city_.lots = city.lots;
        DrawParks();
    }
    rooms_ = sim::RoomIndex(city_);
    floorRooms_.clear();
    roomWays_.clear();
    assignedSpots_.clear();
    crewLines_.clear();
    driverPlans_.clear();
    for (const sim::Building& building : city_.buildings) {
        // A scaffold for a site going up and for a building coming down: the
        // Demolish project names it, the site office room does not (task S7).
        const bool site = IsSite(building) || IsDemolishing(projects, building);
        const auto drawn = shapes_.find(building.id.value);
        if (drawn != shapes_.end() && drawn->second.floors == building.floors &&
            drawn->second.scaffold == site) {
            continue;
        }
        RemoveBuilding(building.id);
        AddBuilding(building, site);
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

// Draws one building the view has not drawn yet: a habitat or workplace a
// project raised on a free plot. It takes the corner its project consumed -
// the slot after the node's older buildings (lower ids, which stand before it
// in the saved order) - exactly where the constructor's placement loop would
// put it. Newer buildings at the node do not count: a site redrawn as it rises
// or finishes would otherwise move a corner on, onto the next one's plot.
vec3 CityView::PlotCenter(const sim::Building& building) const {
    std::uint32_t slot = 0;
    for (const sim::Building& other : city_.buildings) {
        if (other.entrance == building.entrance && other.id < building.id) {
            ++slot;
        }
    }
    const vec2 quadrant = kQuadrants.at(slot % kQuadrants.size());
    // A fifth building at one corner moves to the far side of the block.
    const float ring = slot < kQuadrants.size() ? 1.0F : 3.0F;
    const vec2 offset = LotOffset(building);
    return NodePosition(building.entrance) +
           vec3{quadrant.x * offset.x * ring, 0.0F,
                quadrant.y * offset.y * ring};
}

void CityView::AddBuilding(const sim::Building& building, const bool site) {
    // A building on a frontage stands on its lot's middle, facing its street
    // (task X); one without keeps the corner rule of PlotCenter below.
    vec3 centerOnGround;
    std::uint8_t facing;
    if (building.frontage.IsSet()) {
        centerOnGround = LotCenterOnGround(city_, building);
        facing = sim::FacingOf(city_, building.frontage);
    } else {
        centerOnGround = PlotCenter(building);
        // The street is to the north (-z) when the building sits south of
        // its intersection: face it with the facing's quarter turn (task X,
        // decision 6).
        const bool streetNorth =
            centerOnGround.z > NodePosition(building.entrance).z;
        facing = static_cast<std::uint8_t>(streetNorth ? 2 : 0);
    }
    const float height = static_cast<float>(building.floors) * kFloorHeight;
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
                    building.lotDepth);
        BatchStaticsFor(building.id.value);
        return;
    }
    const BuildingShape& shape = shapes_.at(building.id.value);
    std::vector<StaticItem> kit = KitItems(building, shape);
    // The building's neon lights the street from high on its front (the
    // kit draws its signs): the spot is the plan's front edge, 2.5 m out
    // from the lot, turned by the facing.
    const vec3 signSpot{0.0F, SignHeightMeters(PlanParamsOf(building)),
                        building.lotDepth * 0.5F + 2.5F};
    neonSigns_.push_back(
        {.position = ShapeToWorld(shape, signSpot),
         .color = NeonOf(building),
         .building = building.id});
    // A sign over the door of each ground-floor unit, lit while it is a
    // venue; units open and close, so these are drawn every frame.
    std::vector<const sim::Room*> units;
    for (const sim::Room& room : building.rooms) {
        if (room.floor == 0) {
            units.push_back(&room);
        }
    }
    // The row of signs spans the lot's front, five meters in from its
    // west end, as the old fixed 21 m span did on the old 26 m lot.
    const float span = static_cast<float>(building.lotWidth) - 5.0F;
    const float unitWidth =
        span / static_cast<float>(std::max<std::size_t>(units.size(), 1));
    const float rowStart = -shape.halfWidth / kS + 5.0F;
    const float frontMeters = shape.halfDepth / kS;
    for (std::size_t index = 0; index < units.size(); ++index) {
        const float x = rowStart + (unitWidth * (static_cast<float>(index) + 0.5F));
        unitSigns_.push_back(
            {.room = units[index]->id,
             .panel = ToWorld(shape, 0, {x, 2.6F, frontMeters + 0.075F}),
             .width = std::min(unitWidth - 1.0F, 3.0F) * kS,
             .light = ToWorld(shape, 0, {x, 2.9F, frontMeters + 2.0F})});
        neonSigns_.push_back({.position = unitSigns_.back().light,
                              .color = vec3(0.0F),
                              .building = building.id,
                              .unit = units[index]->id});
    }
    // The kit's pieces, batched under the building with its signs so they
    // hide while it is open.
    statics_.insert(statics_.end(), kit.begin(), kit.end());
    BatchStaticsFor(building.id.value);
}

void CityView::RemoveBuilding(sim::EntityId building) {
    shapes_.erase(building.value);
    buildingBlocks_.erase(building.value);
    std::erase_if(staticBatches_, [id = building.value](const StaticBatch& batch) {
        return batch.building == id;
    });
    for (Neon& neon : neons_) {
        neon.retired = neon.retired || neon.building == building;
    }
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
                      float streetFigureScale) {
    IndexResidents(frame);
    projects_ = frame.projects;
    SubmitUnitSigns(queue);
    robotMarkers_.clear();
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
        AssignSpots(frame, RoomsOn(selection.building, openFloor));
    } else {
        assignedSpots_.clear();
        // No building open: the cutaway's re-plan and its batches go with it.
        interior_.reset();
    }
    navLines_.clear();
    if (showNavigation) {
        AddNavigation(selection.building, openFloor);
    }
    for (const StaticBatch& part : staticBatches_) {
        if (part.building == 0 || part.building != selection.building.value) {
            queue.SubmitOpaqueBatch(part.batch);
        }
    }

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
    for (const RobotFrame& robot : frame.robots) {
        // Drivers on shift are drawn too, although they are not walking.
        const bool driver = driverRank_.contains(robot.id.value);
        if (!driver &&
            (robot.activity != sim::RobotActivity::Walking ||
             !robot.from.IsValid())) {
            continue;
        }
        const auto placed = RobotPosition(robot, renderTick);
        // On the train, or inside a building where it cannot be seen.
        const bool indoors = placed && placed->building.IsValid();
        if (!placed || (indoors && (placed->building != selection.building ||
                                    placed->floor != openFloor))) {
            continue;
        }
        if (showNavigation) {
            AddNavigationWalk(walk_, robot.id == selection.robot ? vec3(1.0F) : vec3{0.2F, 1.0F, 0.4F});
        }
        const vec3 position = placed->position;
        const vec3 direction = placed->direction;
        // Indoors and on trains at life size; in the street larger, so
        // robots stay visible from afar.
        const float scale = indoors || placed->aboard ? kS : figureScale;
        const bool selected = robot.id == selection.robot;
        // Legs swing once per 1.5 m walked.
        const float walked = static_cast<float>(
            (renderTick - static_cast<double>(robot.departedAt)) * 75.0);
        const float phase = walked / 0.75F * std::numbers::pi_v<float>;
        const float yaw = glm::degrees(std::atan2(direction.x, direction.z));
        // The simulation says what the robot holds and how its body is.
        SubmitModel(queue, RobotFigure(!placed->riding ? Pose::Walking
                                       : placed->seated ? Pose::Sitting
                                                        : Pose::Standing,
                                       phase, selected ? kSelected : Accent(robot.id, robot.gangColor),
                                       FigureBodyOf(robot, frame.settings.body)),
                    position, yaw, 0.0F, vec3(1.0F),
                    scale * (selected ? 1.2F : 1.0F));
        robotMarkers_.push_back(
            {.id = robot.id,
             .position = position + vec3{0.0F, 1.0F * scale, 0.0F},
             .radius = kWalkerPickRadius * (scale / kS)});
    }
    SubmitTrains(queue, renderTick);
    if (open != shapes_.end()) {
        SubmitInterior(queue, frame, renderTick, selection);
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
