#pragma once

#include <array>
#include <cstdint>
#include <limits>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "mechapunk/sim/BuildingKinds.hpp"
#include "mechapunk/sim/Centre.hpp"
#include "mechapunk/sim/Guideway.hpp"
#include "mechapunk/sim/Intercity.hpp"
#include "mechapunk/sim/Ids.hpp"
#include "mechapunk/sim/Settings.hpp"
#include "mechapunk/sim/Random.hpp"

namespace mechapunk::sim {

// Walkable point of the city: a street intersection that buildings open
// onto. Coordinates are whole meters on the ground plane (x east, z south).
struct CityNode {
    NodeId id;
    std::int32_t x{};
    std::int32_t z{};
};

// Undirected street segment between two nodes.
struct CityEdge {
    NodeId from;
    NodeId to;
    std::uint32_t lengthMeters{};
};

// Where a building stands (task X, decision 4): the street edge, as its
// `from` and `to` node ids in the order `City::edges` stores them; `side`,
// +1 the right of the direction from `from` to `to` and -1 the left; and
// `offset`, metres along the edge from `from`'s centre to the lot's first
// metre. Saved with the building like the other fields, so it lives here
// with the rest of the saved city; the land around it is `Land.hpp`.
// An unset frontage has `from == to`.
struct Frontage {
    NodeId from;
    NodeId to;
    std::int32_t side{1};
    std::uint32_t offset{};

    bool operator==(const Frontage&) const = default;

    [[nodiscard]] bool IsSet() const { return from != to; }
};

// An entrance to the underground metro at a street corner. Trains run
// between every pair of stations.
struct Station {
    NodeId node;
    std::string name;
};

// One room on one floor. Ids come from the world's entity counter, so a room
// can be referenced directly, and robots always know which room they are in.
struct Room {
    EntityId id;
    std::string name;
    RoomKind kind{RoomKind::Apartment};
    // 0 is the ground floor.
    std::uint32_t floor{};
    // Residents of an apartment, workers of a workspace, guests of a venue.
    std::uint32_t capacity{};
    // Credits charged every midnight; apartments only.
    std::uint32_t rent{};
    // The robot or organization it belongs to.
    EntityId owner;
    // Apartments only.
    ApartmentClass apartmentClass{ApartmentClass::None};
    // Venues only: the price asked, in percent of the kind's base price,
    // and guests since midnight, by which the price is set each night.
    std::uint32_t pricePercent{100};
    std::uint32_t visits{};
    // Nights in a row a venue has stood quiet with its prices cut, or a
    // workspace under half staffed; it closes after enough of them. For an
    // empty unit, nights it has stood empty.
    std::uint32_t quietNights{};
    // The index of the unit this room stands in on its floor's
    // `LabFloorPlan::units`, read from the building's plan (task S5b); 0 for
    // rooms no plan unit was read for. Last so the view's designated
    // initialisers keep working.
    // REQ-127
    std::uint32_t unit{};
};

// Daily working hours of a workplace.
struct Shift {
    std::uint32_t startMinute{};  // Minute of the day the shift starts.
    std::uint32_t lengthMinutes{};
    std::uint32_t wage{};  // Credits paid at the end of each shift.
    // Working hands the job needs: offices 1, workshops 2 (task L, step L11).
    std::uint32_t handsNeeded{1};
};

// One raised floor of a habitat and the housing demand its plan was cut
// with (task S6, step S6a): the four market class shares `World::HomeDemand()`
// asked that night, in the order the demand array counts them (Studio,
// OneBedroom, TwoBedroom, Penthouse), the same array `HabitatPlanParams`
// reads. Only construction-raised floors are listed, sorted by floor; a
// building generation made has none.
// REQ-133
struct FloorDemand {
    std::uint32_t floor{};
    std::array<std::uint16_t, 4> demand{};

    bool operator==(const FloorDemand&) const = default;
};

struct Building {
    EntityId id;
    std::string name;
    BuildingKind kind{BuildingKind::Habitat};
    NodeId entrance;
    std::uint32_t floors{1};
    // How the block is dressed and roofed; see `StyleOf` below.
    BuildingStyle style{BuildingStyle::Slab};
    // The lot it stands on, in whole meters: width along the street,
    // depth back from it (task S4a). `LotFor` picks it where generation
    // makes the building and where construction raises one; the view
    // stands the block on it.
    // REQ-121
    std::uint32_t lotWidth{26};
    std::uint32_t lotDepth{22};
    // Used by workplaces only.
    Shift shift;
    // Sorted by id.
    std::vector<Room> rooms;
    // Sorted by floor: the nights this building's plan was cut with (task S6,
    // step S6a). Last but one so the view's designated initialisers keep
    // working.
    std::vector<FloorDemand> floorDemand;
    // Where the building stands on the land (task X, step X4): the street
    // edge, side and offset its lot stands on, saved like the other fields.
    // Last so the view's designated initialisers keep working.
    // REQ-166
    Frontage frontage;
};

// "plain block", "stepped block", "sawtooth yard", ...: what the style makes of
// a building, to follow "a" in a sentence ("a stepped block of 9 floors").
[[nodiscard]] std::string_view StyleName(BuildingStyle style) noexcept;

// The style of a building, read off the three facts the city already has:
// its id, its kind and its final floor count (the ground floor counted). A
// hash of them picks a style that kind may have and that this many floors
// can carry - a skyscraper needs height, a shed stays low and holds only
// workshops. Never a draw from the city's random stream, so one seed builds
// the city the same way on every machine. The style is settled before the
// floors are filled, since the plates it gives decide what each floor holds.
[[nodiscard]] BuildingStyle StyleOf(BuildingKind kind, EntityId id,
                                    std::uint32_t floors) noexcept;

// The street's width (task X, decision 1): a 16 m carriageway and 3 m
// pavements, read by the sim and the view. A building's front stands on the
// street line, half the street from the centre line.
// REQ-163
inline constexpr std::int32_t kStreetWidthMeters = 22;
inline constexpr std::int32_t kPavementMeters = 3;
inline constexpr std::int32_t kStreetHalfMeters = kStreetWidthMeters / 2;

// Saved city layout. Buildings are kept sorted by id.
struct City {
    std::vector<CityNode> nodes;
    std::vector<CityEdge> edges;
    std::vector<Building> buildings;
    std::vector<Station> stations;
    // The elevated metro laid as track over the city, and the metro lines
    // as round trips over that track. Laid from `stations` whenever they
    // change (generation, and `World::ReviewTransit` while a town grows) and
    // saved with the city, so the timetables and the view read the same
    // geometry on every machine and after a load, and a line that later
    // turns a corner or shares a block keeps the track it was laid with
    // instead of being re-derived from the stations (task N, step N2b).
    Guideway guideway;
    std::vector<TransitLine> lines;
    std::optional<CityCentre> centre;  // REQ-302
    std::optional<IntercityLine> intercity;  // REQ-308: with the station.

    [[nodiscard]] const Building* FindBuilding(EntityId id) const noexcept;
};

// A room together with the building that contains it.
struct RoomRef {
    const Building* building{};
    const Room* room{};
};

// Lookup from room ids to rooms. Derived from a City and never saved; it
// points into the City, which must outlive it and not change.
class RoomIndex {
public:
    explicit RoomIndex(const City& city);
    [[nodiscard]] std::optional<RoomRef> Find(EntityId room) const;
    // Every room of `kind`, in id order.
    [[nodiscard]] const std::vector<RoomRef>& RoomsOfKind(RoomKind kind) const;

private:
    std::unordered_map<std::uint64_t, RoomRef> rooms_;
    std::unordered_map<std::uint8_t, std::vector<RoomRef>> byKind_;
};

struct CityParams {
    // Intersections per side of the square street grid; 0 sizes the grid to
    // the population, so buildings fill about half of the street corners.
    std::uint32_t gridSize{0};
    // Blocks differ in size (task X, decision 2): every column gap and
    // every row gap is drawn from this range, so a block runs from one node
    // to the next in 90 to 230 m (task X, step X7c4: with the corner lots
    // gone a lot stands anywhere along its street, so short blocks just hold
    // fewer buildings). Not saved state: only newly generated cities rescale.
    // REQ-147
    // REQ-164
    std::uint32_t blockMinMeters{90};
    std::uint32_t blockMaxMeters{230};
    // Apartments and workspaces are added until both hold this many.
    std::uint32_t residents{100};
    // How the city is laid out: floors, jobs, rents, stores and stations.
    CitySettings city{};
    DeliverySettings delivery{};  // For its courier depots (REQ-325).
    GoodsSettings goods{};        // For its warehouses (REQ-330).
    std::int64_t workDaysPerWeek{5};
};

// Allocates entity ids; the counter is saved with the world.
struct EntityIdAllocator {
    std::uint64_t next{1};

    EntityId Allocate() noexcept { return EntityId{next++}; }
};

// How central a node of the city is, measured in metres (task X, step X8a):
// 1 at the middle of the box round every node of the city, falling straight
// to 0 at half that box's diagonal. Uneven blocks and the rings a town lays
// count as they measure.
// REQ-170
[[nodiscard]] double CentralityOf(const City& city, NodeId node);

// Builds a connected street grid with a few missing segments, and a metro
// station at every second intersection each way. Every intersection has
// room for four buildings, one on each corner. Buildings rise toward the
// middle of a big city, up to about thirty floors; towns stay low. Habitats,
// concentrated in the west, have stores on the ground floor and apartments
// above; workplaces in the east are split into workspaces over their floors.
[[nodiscard]] City GenerateCity(const CityParams& params, Pcg32& random,
                                EntityIdAllocator& ids);

// Shortest walking distances over the street graph. Derived from a City and
// never saved; results are cached per origin node.
class RoutePlanner {
public:
    explicit RoutePlanner(const City& city);

    // Nothing when `to` cannot be reached from `from`.
    [[nodiscard]] std::optional<std::uint32_t> DistanceMeters(NodeId from,
                                                              NodeId to);
    // Meters to each node, and as streets run both ways, back; kUnreachable
    // where no way leads.
    static constexpr std::uint32_t kUnreachable = std::numeric_limits<std::uint32_t>::max();
    [[nodiscard]] const std::vector<std::uint32_t>& DistancesFrom(NodeId from);
    // Nodes of a shortest route, from `from` to `to` inclusive. Empty when
    // unreachable. Ties between equally short routes are broken the same way
    // on every run.
    [[nodiscard]] std::vector<NodeId> Path(NodeId from, NodeId to);

private:
    struct Neighbor {
        std::uint32_t node{};
        std::uint32_t lengthMeters{};
    };
    struct Tree {
        std::vector<std::uint32_t> distances;
        std::vector<std::uint32_t> previous;
    };
    const Tree& TreeFrom(std::uint32_t origin);

    std::vector<std::vector<Neighbor>> adjacency_;
    std::unordered_map<std::uint32_t, Tree> cache_;
};

}  // namespace mechapunk::sim
