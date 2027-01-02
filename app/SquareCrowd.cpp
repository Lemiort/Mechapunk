// REQ-313
// See SquareCrowd.hpp.

#include "SquareCrowd.hpp"

#include <algorithm>
#include <cmath>
#include <unordered_set>
#include <utility>

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/trigonometric.hpp>

#include "mechapunk/sim/Route.hpp"

namespace mechapunk {
namespace {

// Not everybody sets off at once: within so many minutes.
constexpr double kStaggerMinutes = 0.6;
// The least a listener stays once it is there.
constexpr double kWorthMinutes = 1.0;

std::uint64_t Mix(std::uint64_t robot, std::uint64_t with) {
    std::uint64_t hash = (robot * 0x9E3779B97F4A7C15ULL) ^ (with * 0xC2B2AE3D27D4EB4FULL);
    hash ^= hash >> 29U;
    return (hash * 0xBF58476D1CE4E5B9ULL) >> 32U;
}

float LengthOf(const std::vector<glm::vec3>& way) {
    float length = 0.0F;
    for (std::size_t point = 1; point < way.size(); ++point) {
        length += glm::distance(way[point - 1], way[point]);
    }
    return length;
}

}  // namespace

SquareFigure SquareCrowd::FigureOf(const Guest& guest, double now) {
    const SquareSpot& at = guest.place ? CrowdSpots().at(*guest.place) : SquareSpots().at(guest.spot);
    const SquareFigure there{.position = at.position, .yawDegrees = at.yawDegrees, .seated = at.seated};
    if (guest.way.size() < 2 || now >= guest.ends) {
        return there;
    }
    if (now < guest.begins) {
        return guest.from;
    }
    const double share = std::clamp((now - guest.begins) / (guest.ends - guest.begins), 0.0, 1.0);
    float left = static_cast<float>(share) * LengthOf(guest.way);
    for (std::size_t point = 1; point < guest.way.size(); ++point) {
        const glm::vec3 step = guest.way[point] - guest.way[point - 1];
        const float length = glm::length(step);
        if (length > 0.0F && left <= length) {
            return {.position = guest.way[point - 1] + (step * (left / length)),
                    .yawDegrees = glm::degrees(std::atan2(step.x, step.z)),
                    .walking = true};
        }
        left -= length;
    }
    return there;
}

void SquareCrowd::Update(std::span<const SquareGuest> guests, std::span<const SquareLeaver> leavers,
                         const std::optional<SquareMusic>& music, SquareCorner corner, double now) {
    const bool first = !last_;
    // A pause or another speed takes the picture's minute back a little.
    now = std::max(now, last_.value_or(now));
    last_ = now;

    std::unordered_set<std::uint64_t> here;
    for (const SquareLeaver& leaver : leavers) {
        here.insert(leaver.id);
        const auto found = guests_.find(leaver.id);
        if (found == guests_.end()) {
            continue;
        }
        // From its spot the usual way does.
        const SquareFigure figure = FigureOf(found->second, leaver.leftAt);
        if (figure.position != SquareSpots().at(found->second.spot).position) {
            out_[leaver.id] = SquareWayFrom(figure.position, found->second.spot, corner);
        }
        guests_.erase(found);
    }
    std::erase_if(out_, [&](const auto& entry) { return !here.contains(entry.first); });
    here.clear();
    for (const SquareGuest& guest : guests) {
        here.insert(guest.id);
        const auto [found, added] = guests_.try_emplace(guest.id, Guest{.spot = guest.spot});
        if (!added && found->second.spot != guest.spot) {
            found->second = Guest{.spot = guest.spot};
        }
    }
    std::erase_if(guests_, [&](const auto& entry) { return !here.contains(entry.first); });

    std::vector<bool> taken(CrowdSpots().size(), false);
    for (const auto& [id, guest] : guests_) {
        if (guest.place) {
            taken[*guest.place] = true;
        }
    }
    for (const SquareGuest& guest : guests) {
        Guest& state = guests_.at(guest.id);
        if (now < state.ends) {
            continue;  // One walk after the other.
        }
        state.way.clear();
        const bool plays = music && music->performer == guest.id;
        // One in four stays with its friends or on its bench.
        const bool listens = music && !plays && Mix(guest.id, static_cast<std::uint64_t>(music->startedAt)) % 4U != 0U;
        std::optional<std::size_t> place;
        if (plays && (!taken[0] || state.place == 0U)) {
            place = 0;
        } else if (listens) {
            if (state.place && *state.place != 0U) {
                continue;
            }
            const auto open = std::find(taken.begin() + 1, taken.end(), false);
            if (open != taken.end()) {
                place = static_cast<std::size_t>(open - taken.begin());
            }
        }
        if (place == state.place) {
            continue;
        }
        // From one place in the crowd to another only by its own spot.
        if (state.place) {
            place.reset();
        }
        const std::pair chance{guest.leavesAt, music ? music->startedAt : -1.0};
        if (state.tooLate == chance && !plays) {
            continue;
        }
        std::vector<glm::vec3> way = WayToCrowd(guest.spot, place ? *place : *state.place);
        if (!place) {
            std::ranges::reverse(way);
        }
        const double begins = now + (plays ? 0.0 : kStaggerMinutes * static_cast<double>(Mix(guest.id, 7) % 100U) / 100.0);
        const double ends = begins + (static_cast<double>(LengthOf(way)) / sim::kWalkingMetersPerMinute);
        if (!first && !plays && ends + kWorthMinutes > guest.leavesAt) {
            state.tooLate = chance;
            continue;  // It leaves from where it is.
        }
        const SquareFigure from = FigureOf(state, now);
        if (state.place) {
            taken[*state.place] = false;
        }
        if (place) {
            taken[*place] = true;
        }
        state.place = place;
        if (!first) {
            state.from = from;
            state.way = std::move(way);
            state.begins = begins;
            state.ends = ends;
        }
    }
}

std::optional<SquareFigure> SquareCrowd::Where(std::uint64_t robot, double now) const {
    const auto found = guests_.find(robot);
    if (found == guests_.end()) {
        return std::nullopt;
    }
    SquareFigure figure = FigureOf(found->second, now);
    figure.performs = found->second.place == 0U;
    return figure;
}

const std::vector<glm::vec3>* SquareCrowd::OutWay(std::uint64_t robot) const {
    const auto found = out_.find(robot);
    return found != out_.end() ? &found->second : nullptr;
}

}  // namespace mechapunk
