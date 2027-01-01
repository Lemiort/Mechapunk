#pragma once

// Where a building's lifts run through its core: the shafts the walls are
// built round, the ways of riders lead to and the cars are drawn in.
// REQ-349

#include <cstdint>
#include <optional>
#include <vector>

#include <glm/ext/vector_float3.hpp>

#include "mechapunk/sim/architect/LabPlan.hpp"

namespace mechapunk {

struct LiftShaft {
    LabRect rect;  // Its outside, in the plan's raw lot metres.
    float toward{1.0F};  // The side its door is on along z: +1 or -1.
    float gap{0.55F};  // Half the width of its doorway.
    bool free{false};  // Stands clear of the core's wall: needs a back of its own.

    [[nodiscard]] float Middle() const { return (rect.x0 + rect.x1) * 0.5F; }
    [[nodiscard]] float DoorWall() const { return toward > 0.0F ? rect.z1 : rect.z0; }
    // The point before its door.
    [[nodiscard]] glm::vec3 Door() const { return {Middle(), 0.0F, DoorWall() + (0.7F * toward)}; }
    // Where the way to its door turns in from the hall, for one that stands
    // between its door and the rest of the floor.
    [[nodiscard]] std::optional<glm::vec3> Aside() const {
        return free ? std::optional{glm::vec3{rect.x0 - 0.5F, 0.0F, Door().z}} : std::nullopt;
    }
};

// The shafts of a core: at its east end, from the east wall in, as far as the
// stair's landing leaves room. A shaft is 2.2 m wide, or narrower where the
// core is. A tall building planned with one lift has its second car's shaft
// across the hall, where the core is deep enough for both.
[[nodiscard]] std::vector<LiftShaft> LiftShaftsOf(const KitParams& params, const LabInterior& interior, const LabRect& core);
// Those of a floor; none where it has no plan or no core.
[[nodiscard]] std::vector<LiftShaft> LiftShaftsOf(const KitParams& params, const LabInterior& interior, std::uint32_t floor);

}  // namespace mechapunk
