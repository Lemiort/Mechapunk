#pragma once

// A set of models, one per value of an enum (`Piece`), loaded once from
// models/<folder>/<name>.obj: the robot figure's parts (PartMesh, Props.hpp)
// and the metro's infrastructure (InfraPiece, InfraLook.hpp). A model that
// does not load is left empty and its caller draws without it. Since task
// AH4 the load asks the boot's model store first (ModelMesh below).

#include <array>
#include <cstddef>
#include <exception>
#include <memory>
#include <string>

#include <glm/common.hpp>
#include <glm/ext/vector_float3.hpp>
#include <spdlog/spdlog.h>

#include "BootAssets.hpp"
#include "Mesh.hpp"

namespace mechapunk {

// One model mesh, the store first (task AH4): the boot's imported ModelData
// when it has the path, else the synchronous import, exactly as today. An
// import that fails throws to the caller, which knows whether the file's
// loss already drew its warning when the boot's task failed: a consumer
// that consulted the store stays silent - one warning per failed file -
// and one that did not warns as today (ModelSet::Load, CityMassing.cpp,
// CityTrains.cpp).
// REQ-223
template <typename Ground>
[[nodiscard]] std::unique_ptr<Mesh> ModelMesh(const Ground& ground,
                                              const std::string& path,
                                              const BootAssets* prepared) {
    if (const ModelData* data = PreparedModel(prepared, path); data != nullptr) {
        return std::make_unique<Mesh>(gsl_lite::not_null{ground}, *data);
    }
    return std::make_unique<Mesh>(gsl_lite::not_null{ground}, path);
}

template <typename Piece, std::size_t N>
struct ModelSet {
    std::array<std::unique_ptr<Mesh>, N> meshes{};
    // The size each was modelled at, for a caller stretching it onto a box.
    std::array<glm::vec3, N> sizes{};
    bool loaded{false};

    // `nameOf` gives a piece's file name, "" for a piece with no model.
    // `prepared` is what the boot prepared (task AH4): a piece the store
    // has builds from its ModelData; one it lacks falls back to the
    // synchronous import. With nothing prepared the load is today's.
    template <typename Ground, typename NameOf>
    void Load(const Ground& ground, const char* folder, NameOf nameOf,
              const BootAssets* prepared = nullptr) {
        loaded = true;
        for (std::size_t index = 0; index < N; ++index) {
            const std::string file = nameOf(static_cast<Piece>(index));
            if (file.empty()) {
                continue;
            }
            const std::string name = ModelPath(folder, file);
            try {
                meshes.at(index) = ModelMesh(ground, name, prepared);
                const Bounds& bounds = meshes.at(index)->GetBounds();
                sizes.at(index) = glm::max(bounds.max - bounds.min, glm::vec3(1e-4F));
            } catch (const std::exception& error) {
                // The store lacked the piece and its synchronous import
                // failed too. A store miss is a file the boot's task failed
                // on, and its loss already drew this file's warning when it
                // landed - one warning per failed file - so only the load
                // with nothing prepared warns, as today.
                if (prepared == nullptr) {
                    spdlog::warn("model {} not loaded: {}", name, error.what());
                }
            }
        }
    }

    [[nodiscard]] const Mesh* Of(Piece piece) const {
        return meshes.at(static_cast<std::size_t>(piece)).get();
    }
};

}  // namespace mechapunk
