#pragma once

// The box round a model's points, read from its OBJ file, for tests that have
// no graphics card.

#include <filesystem>
#include <fstream>
#include <limits>
#include <sstream>
#include <string>
#include <vector>

#include <glm/common.hpp>
#include <gtest/gtest.h>

#include "ObjectDraws.hpp"

inline std::vector<glm::vec3> PointsOfModel(const std::string& mesh) {
    std::ifstream in(std::filesystem::path{MECHAPUNK_ASSET_DIR} / (mesh + ".obj"));
    EXPECT_TRUE(in.good()) << mesh;
    std::vector<glm::vec3> points;
    for (std::string line; std::getline(in, line);) {
        if (line.starts_with("v ")) {
            std::istringstream words(line.substr(2));
            glm::vec3& at = points.emplace_back();
            words >> at.x >> at.y >> at.z;
        }
    }
    return points;
}

inline mechapunk::DrawBounds BoundsOfModel(const std::string& mesh) {
    mechapunk::DrawBounds bounds{.minimum = glm::vec3(std::numeric_limits<float>::max()),
                                 .maximum = glm::vec3(std::numeric_limits<float>::lowest())};
    for (const glm::vec3& at : PointsOfModel(mesh)) {
        bounds.minimum = glm::min(bounds.minimum, at);
        bounds.maximum = glm::max(bounds.maximum, at);
    }
    return bounds;
}
