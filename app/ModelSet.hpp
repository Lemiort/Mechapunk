#pragma once

// A set of models, one per value of an enum (`Piece`), loaded once from
// models/<folder>/<name>.obj: the robot figure's parts (PartMesh, Props.hpp)
// and the metro's infrastructure (InfraPiece, InfraLook.hpp). A model that
// does not load is left empty and its caller draws without it.

#include <array>
#include <cstddef>
#include <exception>
#include <memory>
#include <string>

#include <glm/common.hpp>
#include <glm/ext/vector_float3.hpp>
#include <spdlog/spdlog.h>

#include "Mesh.hpp"

namespace mechapunk {

template <typename Piece, std::size_t N>
struct ModelSet {
    std::array<std::unique_ptr<Mesh>, N> meshes{};
    // The size each was modelled at, for a caller stretching it onto a box.
    std::array<glm::vec3, N> sizes{};
    bool loaded{false};

    // `nameOf` gives a piece's file name, "" for a piece with no model.
    template <typename Ground, typename NameOf>
    void Load(const Ground& ground, const char* folder, NameOf nameOf) {
        loaded = true;
        for (std::size_t index = 0; index < N; ++index) {
            const std::string file = nameOf(static_cast<Piece>(index));
            if (file.empty()) {
                continue;
            }
            const std::string name = std::string("models/") + folder + "/" + file + ".obj";
            try {
                meshes.at(index) = std::make_unique<Mesh>(gsl_lite::not_null{ground}, name);
                const Bounds& bounds = meshes.at(index)->GetBounds();
                sizes.at(index) = glm::max(bounds.max - bounds.min, glm::vec3(1e-4F));
            } catch (const std::exception& error) {
                spdlog::warn("model {} not loaded: {}", name, error.what());
            }
        }
    }

    [[nodiscard]] const Mesh* Of(Piece piece) const {
        return meshes.at(static_cast<std::size_t>(piece)).get();
    }
};

}  // namespace mechapunk
