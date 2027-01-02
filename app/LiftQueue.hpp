#pragma once

// Where robots wait for a lift: each has a place of its own beside the doors,
// kept until it has got in, and walks to it and from it. The view's own; the
// simulation knows nothing of it.
// REQ-362

#include <cstdint>
#include <functional>
#include <map>
#include <tuple>
#include <utility>
#include <vector>

#include <glm/ext/vector_float3.hpp>

#include "InteriorCut.hpp"

namespace mechapunk {

// The places before the doors of car `car` on `floor`, nearest first, in
// lot-centred metres: beside the way out of every shaft's doors, clear of
// walls, furniture and the stair, a straight walk from the doors. None where
// the floor has no shaft.
[[nodiscard]] std::vector<glm::vec3> LiftWaitPlaces(const InteriorRead& read, std::uint32_t floor, std::uint32_t car);

// Who stands where before the lifts.
class LiftQueue {
public:
    // Frees the places of those who were not asked for in the last frame.
    void NewFrame();

    // Forgets every place: the open building was planned anew.
    void Clear() {
        held_.clear();
        doors_.clear();
    }

    // The place of `robot` at the doors `door`: its own while it keeps asking,
    // else the nearest that is `apart` from everybody, and with none left the
    // one with the most room. `places` is called once for a pair of doors, until
    // `Clear`.
    // Without any place it is the doors.
    [[nodiscard]] glm::vec3 Take(sim::EntityId building, std::uint32_t floor, std::uint32_t car, std::uint64_t robot,
                                 const glm::vec3& door, float apart, const std::function<std::vector<glm::vec3>()>& places);

private:
    struct Held {
        std::uint64_t robot{};
        std::uint32_t car{};
        glm::vec3 at{};
        std::uint64_t seen{};
    };
    std::map<std::pair<std::uint64_t, std::uint32_t>, std::vector<Held>> held_;  // By building and floor.
    std::map<std::tuple<std::uint64_t, std::uint32_t, std::uint32_t>, std::vector<glm::vec3>> doors_;  // Their places.
    std::uint64_t frame_{1};
};

// A robot on its way between the doors and its place, or on into the car.
struct LiftStand {
    glm::vec3 position{};
    glm::vec3 direction{};
    float speed{};  // World units a minute.
};

// Waiting: it leaves the doors for its place at `settled`.
[[nodiscard]] LiftStand WaitingAt(const glm::vec3& door, const glm::vec3& place, double settled, double now, float speed);

// Getting in: from where it stood at `opens`, by the doors, to `inside`,
// there by `boards`.
[[nodiscard]] LiftStand SteppingIn(const glm::vec3& door, const glm::vec3& place, const glm::vec3& inside, double settled,
                                   double opens, double boards, double now, float speed);

}  // namespace mechapunk
