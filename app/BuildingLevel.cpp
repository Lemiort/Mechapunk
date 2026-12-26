// REQ-285
// How simply a building is drawn. See BuildingLevel.hpp.

#include "BuildingLevel.hpp"

#include <glm/common.hpp>
#include <glm/geometric.hpp>

namespace mechapunk {

float DistanceToBox(glm::vec3 point, glm::vec3 minimum, glm::vec3 maximum) {
    return glm::distance(point, glm::clamp(point, minimum, maximum));
}

BuildingLevel LevelAt(float distance, std::optional<BuildingLevel> before, bool hasSimple,
                      const LevelDistances& distances) {
    // The margin holds back only a building that would lose something.
    const BuildingLevel had = before.value_or(BuildingLevel::Simple);
    const float simple = distances.simple * (had == BuildingLevel::Simple ? 1.0F : distances.margin);
    const float medium = distances.medium * (had == BuildingLevel::Full ? distances.margin : 1.0F);
    if (hasSimple && distance > simple) {
        return BuildingLevel::Simple;
    }
    return distance > medium ? BuildingLevel::Medium : BuildingLevel::Full;
}

}  // namespace mechapunk
