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
        // Padding and dark parts; the piece is fitted to all its meshes' box.
        const auto part = [&](const std::string& file, bool& has) {
            if (!std::filesystem::exists(file + ".obj")) {
                return;
            }
            if (const Mesh* each = Get(file); each != nullptr) {
                bounds.minimum = glm::min(bounds.minimum, each->GetBounds().min);
                bounds.maximum = glm::max(bounds.maximum, each->GetBounds().max);
                has = true;
            }
        };
        part(path + "_soft", kit_.soft.at(index));
        part(path + "_dark", kit_.dark.at(index));
        kit_.bounds.at(index) = bounds;
    }
    return kit_;
}

const Mesh* ModelCache::Of(const KitDraw& draw) {
    if (draw.ornament == Ornament::None) {
        return assets_.cube.get();
    }
    return Get(PathOf(draw.ornament) + (draw.accent ? "_accent" : draw.soft ? "_soft" : draw.dark ? "_dark" : ""));
}

}  // namespace mechapunk
