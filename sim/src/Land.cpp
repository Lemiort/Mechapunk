#include "mechapunk/sim/Land.hpp"

#include <algorithm>
#include <functional>
#include <optional>
#include <stdexcept>
#include <unordered_map>
#include <vector>

namespace mechapunk::sim {
namespace {

// The edge a frontage stands on, as `City::edges` stores it (decision 4),
// or nullptr when its `from` and `to` are not an edge of the city in that
// order.
const CityEdge* EdgeOf(const City& city, const Frontage& frontage) noexcept {
    for (const CityEdge& e : city.edges) {
        if (e.from == frontage.from && e.to == frontage.to) return &e;
    }
    return nullptr;
}

// The edge a frontage stands on, or `std::invalid_argument` when it does not
// stand on an axis-aligned edge of the city: two nodes of the same place, or
// a diagonal edge, have no lot rectangle (decision 3's grid is a lattice, so
// a generated city never holds one).
const CityEdge* AxisAlignedEdgeOf(const City& city, const Frontage& frontage) {
    const CityEdge* edge = EdgeOf(city, frontage);
    if (edge == nullptr) {
        throw std::invalid_argument(
            "Land: the frontage is not an edge of the city");
    }
    const CityNode& a = city.nodes[edge->from.value];
    const CityNode& b = city.nodes[edge->to.value];
    const std::int32_t dx = b.x - a.x;
    const std::int32_t dz = b.z - a.z;
    if ((dx != 0) == (dz != 0)) {
        throw std::invalid_argument("Land: the edge is not axis-aligned");
    }
    return edge;
}

// The street rectangle of an edge (decision 3): 11 m either side of its
// centre line, running 11 m past both its nodes, so the intersection square
// is covered too.
LandRect StreetRect(const City& city, const CityEdge& edge) {
    const CityNode& a = city.nodes[edge.from.value];
    const CityNode& b = city.nodes[edge.to.value];
    const std::int32_t dx = b.x - a.x;
    const std::int32_t dz = b.z - a.z;
    if ((dx != 0) == (dz != 0)) {
        throw std::invalid_argument(
            "Land: an edge of the city is not axis-aligned");
    }
    if (dz == 0) {
        return LandRect{std::min(a.x, b.x) - kStreetHalfMeters,
                        a.z - kStreetHalfMeters,
                        std::max(a.x, b.x) + kStreetHalfMeters,
                        a.z + kStreetHalfMeters};
    }
    return LandRect{a.x - kStreetHalfMeters,
                    std::min(a.z, b.z) - kStreetHalfMeters,
                    a.x + kStreetHalfMeters,
                    std::max(a.z, b.z) + kStreetHalfMeters};
}

// The city's bounding box: the outermost columns and rows of its nodes. A
// ring laid beyond the city joins the nodes on those lines by spokes whose
// street bands reach 11 m past each node into the city (task X, step X4).
struct Extent {
    std::int32_t xMin;
    std::int32_t xMax;
    std::int32_t zMin;
    std::int32_t zMax;
};

Extent ExtentOf(const City& city) noexcept {
    if (city.nodes.empty()) return Extent{0, 0, 0, 0};
    Extent extent{city.nodes.front().x, city.nodes.front().x,
                  city.nodes.front().z, city.nodes.front().z};
    for (const CityNode& node : city.nodes) {
        extent.xMin = std::min(extent.xMin, node.x);
        extent.xMax = std::max(extent.xMax, node.x);
        extent.zMin = std::min(extent.zMin, node.z);
        extent.zMax = std::max(extent.zMax, node.z);
    }
    return extent;
}

// True when `side` of the edge from `a` to `b` faces away from the city's
// nodes - the side a ring's spoke would come from. Only an edge on the
// city's bounding column or row has such a side: there the side points past
// the city's outermost column or row.
bool FacesAway(const Extent& extent, const CityNode& a, const CityNode& b,
               std::int32_t side) noexcept {
    const std::int32_t dx = b.x - a.x;
    const std::int32_t dz = b.z - a.z;
    const std::int32_t ux = dx != 0 ? (dx > 0 ? 1 : -1) : 0;
    const std::int32_t uz = dz != 0 ? (dz > 0 ? 1 : -1) : 0;
    // The side's direction: right of (ux, uz) is (-uz, ux), times `side`.
    const std::int32_t sx = -side * uz;
    const std::int32_t sz = side * ux;
    if (a.x == b.x) {
        if (a.x == extent.xMin) return sx < 0;
        if (a.x == extent.xMax) return sx > 0;
    }
    if (a.z == b.z) {
        if (a.z == extent.zMin) return sz < 0;
        if (a.z == extent.zMax) return sz > 0;
    }
    return false;
}

// The frontage of a lot of `width` by `depth` metres on `edge`, with its end
// at `node` nearest the lot: offsets in 1 m steps outward from that end -
// up from 0 when `node` is `from`, down from `length - width` when it is
// `to` - side +1 then -1 at each offset. The first that fits the land wins.
std::optional<Frontage> FrontageOn(const City& city, const LandMap& land,
                                   NodeId node, const CityEdge& edge,
                                   std::uint32_t width, std::uint32_t depth,
                                   const Extent& extent,
                                   const std::function<bool(const CityEdge&)>& street) {
    if (street != nullptr && !street(edge)) return std::nullopt;
    // The plot: the lot and its margin at both ends along the street.
    const std::int32_t plot = static_cast<std::int32_t>(width) + (2 * kLotMarginMeters);
    if (plot > static_cast<std::int32_t>(edge.lengthMeters)) return std::nullopt;
    const bool fromEnd = (node == edge.from);
    if (!fromEnd && node != edge.to) return std::nullopt;
    const std::int32_t last = static_cast<std::int32_t>(edge.lengthMeters) - plot;
    for (std::int32_t side : {1, -1}) {
        // On the far side of an edge on the city's bounding column or row a
        // future ring's spoke would run its street band over the lot: the
        // band reaches 11 m past each of the edge's end nodes, so there the
        // lot's span along the edge keeps 11 m clear of both ends (task X,
        // step X4). On the city's inner side the intersection squares at the
        // edge's ends already keep that clear where the crossing street is
        // there, and a spoke's band reaches only 11 m past a node while an
        // inner lot stands a whole 11 m past it, so there the lot may stand
        // at the ends.
        const std::int32_t clear =
            FacesAway(extent, city.nodes[edge.from.value],
                      city.nodes[edge.to.value], side)
                ? kStreetHalfMeters
                : 0;
        for (std::int32_t step = clear; step <= last - clear; ++step) {
            const std::uint32_t offset = fromEnd
                                             ? static_cast<std::uint32_t>(step)
                                             : static_cast<std::uint32_t>(last - step);
            const Frontage frontage{edge.from, edge.to, side, offset};
            if (land.Fits(LotRect(city, frontage, width, depth))) {
                return frontage;
            }
        }
    }
    return std::nullopt;
}

// The nodes one edge hop from `nodes`, in id order and never one already
// visited. Traversal walks every street; the `street` filter decides only
// where a lot may stand.
std::vector<NodeId> NeighboursOf(const City& city,
                                 const std::vector<NodeId>& nodes,
                                 std::vector<NodeId>& visited) {
    std::vector<NodeId> next;
    for (NodeId node : nodes) {
        for (const CityEdge& e : city.edges) {
            NodeId other;
            if (e.from == node) {
                other = e.to;
            } else if (e.to == node) {
                other = e.from;
            } else {
                continue;
            }
            if (std::find(visited.begin(), visited.end(), other) ==
                visited.end()) {
                visited.push_back(other);
                next.push_back(other);
            }
        }
    }
    std::sort(next.begin(), next.end());
    return next;
}

// The bucket coordinate of a metre: floor division by 64, so a bucket is 64
// m wide on either side of 0 (bucket -1 covers [-64, -1], bucket 0 [0, 63]).
// C++ division truncates towards zero, hence the adjustment for negatives.
std::int32_t BucketCoord(std::int32_t metres) noexcept {
    return metres >= 0 ? metres / 64 : (metres - 63) / 64;
}

// The rectangle with the `kLotMarginMeters` ring round it.
LandRect Grown(const LandRect& rect) noexcept {
    return LandRect{rect.x0 - kLotMarginMeters, rect.z0 - kLotMarginMeters,
                    rect.x1 + kLotMarginMeters, rect.z1 + kLotMarginMeters};
}

}  // namespace

bool Overlaps(const LandRect& a, const LandRect& b) noexcept {
    return a.x0 < b.x1 && b.x0 < a.x1 && a.z0 < b.z1 && b.z0 < a.z1;
}

LandRect LotRect(const City& city, const Frontage& frontage,
                 std::uint32_t width, std::uint32_t depth) {
    const CityEdge* edge = AxisAlignedEdgeOf(city, frontage);
    const CityNode& a = city.nodes[edge->from.value];
    const CityNode& b = city.nodes[edge->to.value];
    const std::int32_t dx = b.x - a.x;
    const std::int32_t dz = b.z - a.z;
    // The unit direction from `from` to `to`, and the side's direction:
    // right of (ux, uz) is (-uz, ux) (decision 4), times `side`.
    const std::int32_t ux = dx != 0 ? (dx > 0 ? 1 : -1) : 0;
    const std::int32_t uz = dz != 0 ? (dz > 0 ? 1 : -1) : 0;
    const std::int32_t sx = -frontage.side * uz;
    const std::int32_t sz = frontage.side * ux;
    // Along the edge from `from`: [offset, offset + width); across it, from
    // the street line back over [11, 11 + depth) on the side.
    // The footprint stands kLotMarginMeters in from the plot's start and
    // from the street line.
    const std::int32_t s0 = static_cast<std::int32_t>(frontage.offset) + kLotMarginMeters;
    const std::int32_t s1 = s0 + static_cast<std::int32_t>(width);
    const std::int32_t p0 = kStreetHalfMeters + kLotMarginMeters;
    const std::int32_t p1 = p0 + static_cast<std::int32_t>(depth);
    // The edge is axis-aligned, so the lot's corners are the rectangle's
    // extremes on both axes: start from one corner, take the min and max
    // of all four.
    LandRect rect{a.x + ux * s0 + sx * p0, a.z + uz * s0 + sz * p0,
                  a.x + ux * s0 + sx * p0, a.z + uz * s0 + sz * p0};
    for (std::int32_t s : {s0, s1}) {
        for (std::int32_t p : {p0, p1}) {
            const std::int32_t x = a.x + ux * s + sx * p;
            const std::int32_t z = a.z + uz * s + sz * p;
            rect.x0 = std::min(rect.x0, x);
            rect.x1 = std::max(rect.x1, x);
            rect.z0 = std::min(rect.z0, z);
            rect.z1 = std::max(rect.z1, z);
        }
    }
    return rect;
}

std::uint8_t FacingOf(const City& city, const Frontage& frontage) {
    const CityEdge* edge = AxisAlignedEdgeOf(city, frontage);
    const CityNode& a = city.nodes[edge->from.value];
    const CityNode& b = city.nodes[edge->to.value];
    const std::int32_t dx = b.x - a.x;
    const std::int32_t dz = b.z - a.z;
    const std::int32_t ux = dx != 0 ? (dx > 0 ? 1 : -1) : 0;
    const std::int32_t uz = dz != 0 ? (dz > 0 ? 1 : -1) : 0;
    // The building faces its street: opposite the side's direction
    // (decision 6). The facing direction is side x (uz, -ux); facing f
    // points (0, 1), (1, 0), (0, -1) or (-1, 0) for f = 0, 1, 2, 3.
    const std::int32_t fx = frontage.side * uz;
    const std::int32_t fz = -frontage.side * ux;
    return static_cast<std::uint8_t>(
        fz > 0 ? 0 : (fz < 0 ? 2 : (fx > 0 ? 1 : 3)));
}

// REQ-166
NodeId EntranceOf(const City& city, const Frontage& frontage,
                  std::uint32_t width) {
    const CityEdge* edge = AxisAlignedEdgeOf(city, frontage);
    // The middle of the lot along the street, doubled to stay whole: 2 x
    // (offset + width / 2). `from` is the nearer end when that is at most
    // half the edge, `from` on a tie.
    const std::int64_t middle2 =
        2 * static_cast<std::int64_t>(frontage.offset + kLotMarginMeters) + width;
    return middle2 <= static_cast<std::int64_t>(edge->lengthMeters)
               ? edge->from
               : edge->to;
}

bool FrontageKeepsSpokeClear(const City& city, const Frontage& frontage,
                             std::uint32_t width) {
    const CityEdge* edge = AxisAlignedEdgeOf(city, frontage);
    // The plot: the lot and its `kLotMarginMeters` ring at both ends along
    // the street, as `FrontageOn` measures it. It must fit the edge.
    const std::int32_t plot =
        static_cast<std::int32_t>(width) + (2 * kLotMarginMeters);
    if (plot > static_cast<std::int32_t>(edge->lengthMeters)) return false;
    // On a side a future ring's spoke would come from - the side faces away
    // from the city's bounding column or row - the plot keeps
    // `kStreetHalfMeters` clear of both the edge's ends; on the city's inner
    // side the crossing streets' intersection squares already keep it clear.
    const std::int32_t clear =
        FacesAway(ExtentOf(city), city.nodes[edge->from.value],
                  city.nodes[edge->to.value], frontage.side)
            ? kStreetHalfMeters
            : 0;
    // The plot spans [offset, offset + plot] from `from`; it keeps `clear`
    // at both ends.
    const std::int32_t offset = static_cast<std::int32_t>(frontage.offset);
    return offset >= clear &&
           (offset + plot) <=
               static_cast<std::int32_t>(edge->lengthMeters) - clear;
}

LandMap::Bucket LandMap::BucketOf(std::int32_t x, std::int32_t z) noexcept {
    // Packs the bucket coordinates it is given (already divided by 64 by
    // BucketCoord) into one integer. The two 32-bit halves never overlap,
    // so negative coordinates keep their own bucket.
    return (static_cast<std::uint64_t>(static_cast<std::uint32_t>(x)) << 32) |
           static_cast<std::uint32_t>(z);
}

void LandMap::Index(
    std::unordered_map<LandMap::Bucket, std::vector<LandRect>>& buckets,
    const LandRect& rect) {
    // Every bucket a cell of the rectangle touches, so two overlapping
    // rectangles always share a bucket.
    for (std::int32_t bx = BucketCoord(rect.x0);
         bx <= BucketCoord(rect.x1 - 1); ++bx) {
        for (std::int32_t bz = BucketCoord(rect.z0);
             bz <= BucketCoord(rect.z1 - 1); ++bz) {
            buckets[BucketOf(bx, bz)].push_back(rect);
        }
    }
}

LandMap::LandMap(const City& city) {
    for (const CityEdge& edge : city.edges) {
        Index(streets_, StreetRect(city, edge));
    }
    // Here rather than in `LandOf`, so that nobody who makes a map of its own
    // forgets it. REQ-302
    for (const LandRect& kept : CentreLand(city)) {
        Take(kept);
    }
}

void LandMap::Take(const LandRect& rect) { Index(taken_, Grown(rect)); }

bool LandMap::Fits(const LandRect& lot) const {
    const LandRect rect = Grown(lot);
    // The rectangles that can overlap `rect` are the ones in the buckets
    // its cells touch; the rest are far away by construction.
    for (std::int32_t bx = BucketCoord(rect.x0);
         bx <= BucketCoord(rect.x1 - 1); ++bx) {
        for (std::int32_t bz = BucketCoord(rect.z0);
             bz <= BucketCoord(rect.z1 - 1); ++bz) {
            const Bucket bucket = BucketOf(bx, bz);
            if (const auto found = streets_.find(bucket); found != streets_.end()) {
                for (const LandRect& street : found->second) {
                    if (Overlaps(rect, street)) return false;
                }
            }
            if (const auto found = taken_.find(bucket); found != taken_.end()) {
                for (const LandRect& lot : found->second) {
                    if (Overlaps(rect, lot)) return false;
                }
            }
        }
    }
    return true;
}

LandMap LandOf(const City& city) {
    LandMap land(city);
    for (const Building& building : city.buildings) {
        if (building.frontage.IsSet()) {
            land.Take(LotRect(city, building.frontage, building.lotWidth,
                              building.lotDepth));
        }
    }
    return land;
}

std::optional<Frontage> FindFrontage(
    const City& city, const LandMap& land, NodeId near, std::uint32_t width,
    std::uint32_t depth, std::uint32_t reach,
    const std::function<bool(const CityEdge&)>& street) {
    const Extent extent = ExtentOf(city);
    // The edges touching `near`, in `City::edges` order.
    std::vector<const CityEdge*> touching;
    for (const CityEdge& e : city.edges) {
        if (e.from == near || e.to == near) touching.push_back(&e);
    }
    for (const CityEdge* e : touching) {
        if (auto frontage =
                FrontageOn(city, land, near, *e, width, depth, extent, street)) {
            return frontage;
        }
    }
    if (reach == 0) return std::nullopt;
    // Breadth first over nodes 1 to `reach` edge hops away, nodes in id
    // order at each hop, the same search at each of them.
    std::vector<NodeId> frontier{near};
    std::vector<NodeId> visited{near};
    for (std::uint32_t hop = 0; hop < reach; ++hop) {
        frontier = NeighboursOf(city, frontier, visited);
        for (NodeId node : frontier) {
            for (const CityEdge& e : city.edges) {
                if (e.from != node && e.to != node) continue;
                if (auto frontage = FrontageOn(city, land, node, e, width,
                                               depth, extent, street)) {
                    return frontage;
                }
            }
        }
        if (frontier.empty()) break;
    }
    return std::nullopt;
}

// REQ-171
std::uint64_t FrontageMeters(const City& city) {
    std::uint64_t meters = 0;
    for (const CityEdge& edge : city.edges) {
        const std::int64_t street = static_cast<std::int64_t>(edge.lengthMeters) - (2 * static_cast<std::int64_t>(kStreetHalfMeters));
        meters += 2 * static_cast<std::uint64_t>(std::max<std::int64_t>(0, street));
    }
    return meters;
}

std::int32_t ClearRingGap(const City& city, std::int32_t drawn) {
    const auto [west, east] = std::ranges::minmax(city.nodes, {}, &CityNode::x);
    const auto [north, south] = std::ranges::minmax(city.nodes, {}, &CityNode::z);
    std::uint32_t deepest = 0;
    for (const Building& building : city.buildings) {
        if (!building.frontage.IsSet()) {
            continue;
        }
        const LandRect rect = LotRect(city, building.frontage, building.lotWidth, building.lotDepth);
        if (rect.x0 < west.x || rect.x1 > east.x || rect.z0 < north.z || rect.z1 > south.z) {
            deepest = std::max(deepest, building.lotDepth);
        }
    }
    return std::max(drawn, static_cast<std::int32_t>(deepest) + (2 * (kStreetHalfMeters + kLotMarginMeters)));
}

}  // namespace mechapunk::sim
