// REQ-260

#include "ModelCache.hpp"

#include <spdlog/spdlog.h>

#include <exception>
#include <filesystem>

#include <glm/common.hpp>

namespace mechapunk {

namespace {

std::string PathOf(Ornament ornament) {
    return std::string("models/deco/") + OrnamentName(ornament);
}

}  // namespace

const Mesh* ModelCache::Get(const std::string& path) {
    auto [found, fresh] = meshes_.try_emplace(path);
    if (fresh) {
        try {
            found->second = std::make_unique<Mesh>(gsl_lite::not_null{assets_.ground}, path + ".obj");
        } catch (const std::exception& error) {
            spdlog::warn("model {}.obj not loaded: {}", path, error.what());
            missing_.insert(path + ".obj");
        }
    }
    return found->second.get();
}

const KitMeshes& ModelCache::Kit() {
    if (kitLoaded_) {
        return kit_;
    }
    kitLoaded_ = true;
    for (std::size_t index = 1; index < kOrnaments; ++index) {
        const std::string path = PathOf(static_cast<Ornament>(index));
        const Mesh* mesh = Get(path);
        if (mesh == nullptr) {
            continue;
        }
        KitMeshBounds bounds{.minimum = mesh->GetBounds().min, .maximum = mesh->GetBounds().max};
        kit_.accent.at(index) = std::filesystem::exists(path + "_accent.obj") && Get(path + "_accent") != nullptr;
        // Padding, drawn in fabric; the piece is fitted to both meshes' box.
        if (std::filesystem::exists(path + "_soft.obj")) {
            if (const Mesh* soft = Get(path + "_soft"); soft != nullptr) {
                bounds.minimum = glm::min(bounds.minimum, soft->GetBounds().min);
                bounds.maximum = glm::max(bounds.maximum, soft->GetBounds().max);
                kit_.soft.at(index) = true;
            }
        }
        kit_.bounds.at(index) = bounds;
    }
    return kit_;
}

const Mesh* ModelCache::Of(const KitDraw& draw) {
    if (draw.ornament == Ornament::None) {
        return assets_.cube.get();
    }
    return Get(PathOf(draw.ornament) + (draw.accent ? "_accent" : draw.soft ? "_soft" : ""));
}

}  // namespace mechapunk
