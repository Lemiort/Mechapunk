// REQ-259
// What the city view draws for building sites, parks, platforms and depots, as
// text, one line a copy, sorted. Two files from the same city are equal when
// moving the drawing code changed nothing (specs/006-object-viewer/quickstart.md).

#include <algorithm>
#include <cstddef>
#include <filesystem>
#include <format>
#include <fstream>
#include <map>
#include <print>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "Buildings.hpp"
#include "CityViewInternal.hpp"
#include "Material.hpp"
#include "ParkPlan.hpp"
#include "RenderQueue.hpp"

namespace mechapunk {

namespace {

// -0 and 0 read alike.
float Plain(float value) { return value == 0.0F ? 0.0F : value; }

std::string Numbers(glm::vec3 v) {
    return std::format("{:.4f} {:.4f} {:.4f}", Plain(v.x), Plain(v.y), Plain(v.z));
}

}  // namespace

void BuildingTrial::WriteDraws(CityView& view, const std::filesystem::path& file) {
    const RenderAssets& assets = view.assets_;
    // The base colour texture tells one pattern from another.
    std::map<const Texture2D*, std::size_t> patterns;
    for (std::size_t pattern = kPatterns; pattern-- > 0;) {
        const auto material = assets.palette->Get(glm::vec3(1.0F), Finish::Matte, static_cast<Pattern>(pattern));
        patterns[material->GetBaseColorTexture().get()] = pattern;
    }
    const auto meshName = [&](const Mesh* mesh) -> std::string {
        if (mesh == assets.cube.get()) {
            return "cube";
        }
        if (mesh == assets.plane.get()) {
            return "plane";
        }
        for (std::size_t piece = 0; piece < kInfraPieces; ++piece) {
            if (view.infraMeshes_.Of(static_cast<InfraPiece>(piece)) == mesh) {
                return InfraPieceName(static_cast<InfraPiece>(piece));
            }
        }
        return "unknown";
    };
    std::vector<std::string> lines;
    std::map<std::string, std::size_t> counts;
    const auto add = [&](const std::string& section, const Mesh* mesh, const Transform& transform,
                         const Material& material, float opacity) {
        const glm::vec4 color = material.GetBaseColor();
        const auto pattern = patterns.find(material.GetBaseColorTexture().get());
        lines.push_back(std::format(
            "{}|{}|at {}|turn {}|size {}|color {} {:.4f}|finish {:.3f} {:.3f}|glow {}|pattern {}|opacity {:.3f}", section,
            meshName(mesh), Numbers(transform.position), Numbers(transform.rotationDegrees), Numbers(transform.scale),
            Numbers(glm::vec3(color)), color.a, material.GetMetallic(), material.GetRoughness(),
            Numbers(material.GetEmissiveColor()), pattern == patterns.end() ? std::size_t{0} : pattern->second, opacity));
        ++counts[section];
    };
    const auto take = [&](const std::string& section) {
        for (const StaticCopy& copy : view.statics_) {
            add(section, copy.mesh, copy.transform, *copy.material, 1.0F);
        }
        view.statics_.clear();
    };

    view.statics_.clear();
    for (const sim::Building& building : view.city_.buildings) {
        const auto found = view.shapes_.find(building.id.value);
        if (found == view.shapes_.end() || !found->second.scaffold) {
            continue;
        }
        view.AddScaffold(building.floors, found->second.center, building.lotWidth, building.lotDepth,
                         found->second.facing);
        take("site");
    }

    ParkPlan parks;
    for (const ParkPlan::Square& square : parks.Update(view.city_)) {
        for (const ParkLot& park : parks.In(square)) {
            sim::Pcg32 random = sim::Pcg32::FromSeed(view.seed_, park.stream);
            view.AddPark(park.lot, random);
        }
    }
    take("park");

    // The guideway with its depots, and its viaducts and rails.
    const auto metro = [&](const std::string& prefix) {
        view.tracks_.Clear();
        view.AddGuideway();
        take(prefix + "track-and-depot");
        for (const auto& [square, cell] : view.tracks_.cells_) {
            for (const StaticCopy& copy : cell.nearCopies) {
                add(prefix + "viaduct-near", copy.mesh, copy.transform, *copy.material, 1.0F);
            }
            for (const StaticCopy& copy : cell.farCopies) {
                add(prefix + "viaduct-far", copy.mesh, copy.transform, *copy.material, 1.0F);
            }
            for (const StaticCopy& copy : cell.alwaysCopies) {
                add(prefix + "rail", copy.mesh, copy.transform, *copy.material, 1.0F);
            }
        }
    };
    metro("");
    view.AddStations();
    take("platform");

    RenderQueue queue;
    view.SubmitStationRoofs(queue);
    for (const MeshRenderCommand& command : queue.GetOpaqueMeshes()) {
        add("roof", &command.mesh.get(), command.transform, *command.material, 1.0F);
    }
    for (const MeshRenderCommand& command : queue.GetTransparentMeshes()) {
        add("roof-glass", &command.mesh.get(), command.transform, *command.material, command.opacity);
    }

    std::size_t roofDepots = 0;
    std::size_t laidDepots = 0;
    for (std::uint32_t line = 0; line < view.depots_.size(); ++line) {
        roofDepots += view.depots_[line] ? 1 : 0;
        laidDepots += view.LaidDepot(line) ? 1 : 0;
    }
    std::println("depots: {} on a roof, {} beyond the edge, {} of them with laid track", roofDepots,
                 view.depots_.size() - roofDepots, laidDepots);
    // The other two ways a depot is drawn, which a city may not have: the
    // track the view draws itself on a roof, and beyond the edge. The view
    // is spoilt for anything else after this.
    for (auto& line : view.city_.lines) {
        line.fromDepot.clear();
    }
    metro("own-track:");
    for (auto& depot : view.depots_) {
        depot.reset();
    }
    metro("edge:");

    std::ranges::sort(lines);
    std::ofstream out(file, std::ios::binary);
    for (const std::string& line : lines) {
        out << line << '\n';
    }
    if (!out) {
        throw std::runtime_error(std::format("cannot write {}", file.string()));
    }
    for (const auto& [section, count] : counts) {
        std::println("{}: {}", section, count);
    }
}

}  // namespace mechapunk
