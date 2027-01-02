#pragma once

// REQ-313
// The crowd that gathers when somebody plays on the central square: who goes
// there, how it walks between its spot and its place in the crowd, and
// where it sets off from when it leaves the square. Nobody jumps when the music
// starts or ends. Pure, in meters about the middle of the square.

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <unordered_map>
#include <utility>
#include <vector>

#include <glm/ext/vector_float3.hpp>

#include "SquareSpots.hpp"

namespace mechapunk {

// A visitor who is there: its spot of SquareSpots, and the minute it leaves.
struct SquareGuest {
    std::uint64_t id{};
    std::size_t spot{};
    double leavesAt{};
};
// One on its way out of the square.
struct SquareLeaver {
    std::uint64_t id{};
    double leftAt{};
};
struct SquareMusic {
    std::uint64_t performer{};
    double startedAt{};
};
struct SquareFigure {
    glm::vec3 position{0.0F};
    float yawDegrees{};
    bool seated{false};
    bool walking{false};
    bool performs{false};
};

class SquareCrowd {
public:
    // Once a picture. At the first, those who listen are already there.
    void Update(std::span<const SquareGuest> guests, std::span<const SquareLeaver> leavers,
                const std::optional<SquareMusic>& music, SquareCorner corner, double now);
    [[nodiscard]] std::optional<SquareFigure> Where(std::uint64_t robot, double now) const;
    // The way to the corner of one who left from elsewhere than its spot.
    [[nodiscard]] const std::vector<glm::vec3>* OutWay(std::uint64_t robot) const;

private:
    struct Guest {
        std::size_t spot{};
        std::optional<std::size_t> place;  // In the crowd; none at its spot.
        std::vector<glm::vec3> way;        // Being walked, from `begins` to `ends`.
        SquareFigure from;                 // Until it begins.
        double begins{};
        double ends{};
        // Too little time to walk: until it stays longer or the music changes.
        std::optional<std::pair<double, double>> tooLate;
    };
    [[nodiscard]] static SquareFigure FigureOf(const Guest& guest, double now);

    std::unordered_map<std::uint64_t, Guest> guests_;
    std::unordered_map<std::uint64_t, std::vector<glm::vec3>> out_;
    std::optional<double> last_;
};

}  // namespace mechapunk
