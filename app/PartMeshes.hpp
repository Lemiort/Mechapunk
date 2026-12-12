#pragma once

// The models a prop's boxes can be drawn as (`PartMesh`, Props.hpp): the robot
// figure's parts, loaded once from models/robot/; a model that does not load
// is left out, and its box is drawn instead.

#include <array>
#include <exception>
#include <memory>
#include <string>

#include <glm/common.hpp>
#include <glm/ext/vector_float3.hpp>
#include <spdlog/spdlog.h>

#include "Mesh.hpp"
#include "Props.hpp"

namespace mechapunk {

struct PartMeshes {
    std::array<std::unique_ptr<Mesh>, kPartMeshes> meshes{};
    // The size each was modelled at: a part's box over it is the stretch.
    std::array<glm::vec3, kPartMeshes> sizes{};
    bool loaded{false};

    template <typename Ground>
    void Load(const Ground& ground) {
        loaded = true;
        for (std::size_t index = 1; index < kPartMeshes; ++index) {
            const std::string name =
                std::string("models/robot/") + PartMeshName(static_cast<PartMesh>(index)) + ".obj";
            try {
                meshes.at(index) = std::make_unique<Mesh>(gsl_lite::not_null{ground}, name);
                const Bounds& bounds = meshes.at(index)->GetBounds();
                sizes.at(index) = glm::max(bounds.max - bounds.min, glm::vec3(1e-4F));
            } catch (const std::exception& error) {
                spdlog::warn("robot part {} not loaded, drawn as its box: {}", name, error.what());
            }
        }
    }
};

}  // namespace mechapunk
