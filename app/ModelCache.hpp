#pragma once

// REQ-260
// The viewer's models, each loaded when it is first wanted and kept. A file
// that will not load is named once and remembered.

#include <map>
#include <memory>
#include <set>
#include <string>

#include "GameRenderer.hpp"
#include "KitLook.hpp"
#include "Mesh.hpp"

namespace mechapunk {

class ModelCache {
public:
    explicit ModelCache(RenderAssets& assets) : assets_(assets) {}

    // The model at `path` (without ".obj"); null when it will not load.
    [[nodiscard]] const Mesh* Get(const std::string& path);
    // The ornaments' boxes and which of them have lit and padded parts, as
    // the city view has them; loads them all on the first call.
    [[nodiscard]] const KitMeshes& Kit();
    // The mesh a draw of the kit names.
    [[nodiscard]] const Mesh* Of(const KitDraw& draw);
    [[nodiscard]] const std::set<std::string>& Missing() const noexcept { return missing_; }

private:
    RenderAssets& assets_;
    std::map<std::string, std::unique_ptr<Mesh>> meshes_;
    std::set<std::string> missing_;
    KitMeshes kit_;
    bool kitLoaded_{false};
};

}  // namespace mechapunk
