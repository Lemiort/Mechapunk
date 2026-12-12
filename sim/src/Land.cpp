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

// The frontage of a lot of `width` by `depth` metres on `edge`, with its end
// at `node` nearest the lot: offsets in 1 m steps outward from that end -
// up from 0 when `node` is `from`, down from `length - width` when it is
// `to` - side +1 then -1 at each offset. The first that fits the land wins.
std::optional<Frontage> FrontageOn(const City& city, const LandMap& land,
                                   NodeId node, const CityEdge& edge,
                                   std::uint32_t width, std::uint32_t depth,
                                   const std::function<bool(const CityEdge&)>& street) {
    if (street != nullptr && !street(edge)) return std::nullopt;
    if (width > edge.lengthMeters) return std::nullopt;
    const bool fromEnd = (node == edge.from);
    if (!fromEnd && node != edge.to) return std::nullopt;
    for (std::int32_t side : {1, -1}) {
        for (std::uint32_t step = 0; step <= edge.lengthMeters - width; ++step) {
            const std::uint32_t offset =
                fromEnd ? step : edge.lengthMeters - width - step;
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
    const std::int32_t s0 = static_cast<std::int32_t>(frontage.offset);
    const std::int32_t s1 = s0 + static_cast<std::int32_t>(width);
    const std::int32_t p0 = kStreetHalfMeters;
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

NodeId EntranceOf(const City& city, const Frontage& frontage,
                  std::uint32_t width) {
    const CityEdge* edge = AxisAlignedEdgeOf(city, frontage);
    // The middle of the lot along the street, doubled to stay whole: 2 x
    // (offset + width / 2). `from` is the nearer end when that is at most
    // half the edge, `from` on a tie.
    const std::int64_t middle2 =
        2 * static_cast<std::int64_t>(frontage.offset) + width;
    return middle2 <= static_cast<std::int64_t>(edge->lengthMeters)
               ? edge->from
               : edge->to;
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
}

void LandMap::Take(const LandRect& rect) { Index(taken_, rect); }

bool LandMap::Fits(const LandRect& rect) const {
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

std::optional<Frontage> FindFrontage(
    const City& city, const LandMap& land, NodeId near, std::uint32_t width,
    std::uint32_t depth, std::uint32_t reach,
    const std::function<bool(const CityEdge&)>& street) {
    // The edges touching `near`, in `City::edges` order.
    std::vector<const CityEdge*> touching;
    for (const CityEdge& e : city.edges) {
        if (e.from == near || e.to == near) touching.push_back(&e);
    }
    for (const CityEdge* e : touching) {
        if (auto frontage = FrontageOn(city, land, near, *e, width, depth, street)) {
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
                if (auto frontage = FrontageOn(city, land, node, e, width, depth, street)) {
                    return frontage;
                }
            }
        }
        if (frontier.empty()) break;
    }
    return std::nullopt;
}

}  // namespace mechapunk::sim