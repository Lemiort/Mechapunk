// REQ-039
// The windows of the cyberpunk homes (apartment slab, setback block,
// terraced, deck access): glass pods standing out of the wall, bands of dark glass with
// a lit line under them, narrow slits deep in the concrete, and square
// windows in deep concrete frames. Each building wears two of them, by a
// rule: a slab the first on its long faces and the second on its ends; a
// setback or terraced block changes from one to the other tier by tier; a
// deck access block wears the first at the back, the second on its ends, and
// a flush one (bands or slits) behind its walkways, where nothing may stand
// out.

#include <algorithm>
#include <cstdint>
#include <utility>
#include <vector>

#include "BuildingKitInternal.hpp"

namespace mechapunk::kit {

namespace {

constexpr int kKinds = kHomeWindows - 1;  // All but FromSeed.

HomeWindow Nth(std::uint32_t index) {
    return static_cast<HomeWindow>(1U + (index % static_cast<std::uint32_t>(kKinds)));
}

}  // namespace

HomeWindow Builder::WindowOf(const Edge& edge) const {
    const std::uint32_t first = p_.homeWindow == HomeWindow::FromSeed
                                    ? Hash(p_.seed, 960U) % static_cast<std::uint32_t>(kKinds)
                                    : static_cast<std::uint32_t>(p_.homeWindow) - 1U;
    const std::uint32_t second = first + 1U + (Hash(p_.seed, 961U) % static_cast<std::uint32_t>(kKinds - 1));
    if (p_.style == LabStyle::Slab) {
        return Nth(edge.alongX ? first : second);
    }
    if (p_.style == LabStyle::Gallery) {
        if (edge.alongX && edge.out > 0.0F) {
            const auto flush = [](HomeWindow window) { return window == HomeWindow::Bands || window == HomeWindow::Slits; };
            return flush(Nth(first)) ? Nth(first) : flush(Nth(second)) ? Nth(second) : HomeWindow::Bands;
        }
        return Nth(edge.alongX ? first : second);
    }
    return Nth(edge.mass % 2 == 0 ? first : second);
}

void Builder::ModernOpenings(HomeWindow window, float length, std::vector<Opening>& openings) const {
    const float clear = p_.floorHeight - p_.slabThickness;
    const auto head = [&](float y) { return std::min(y, clear - 0.15F); };
    switch (window) {
        case HomeWindow::FromSeed:
        case HomeWindow::Pods:
            for (const auto& [a, b] : Bays(length)) {
                const float width = std::min(2.4F, (b - a) - 1.0F);
                if (width > 0.8F) {
                    const float middle = (a + b) * 0.5F;
                    openings.push_back({middle - (width * 0.5F), middle + (width * 0.5F), 0.5F, head(2.5F), false});
                }
            }
            break;
        case HomeWindow::Bands:
            if (length > 2.0F) {
                openings.push_back({0.6F, length - 0.6F, 0.9F, head(2.3F), true});
            }
            break;
        case HomeWindow::Slits:
            for (const auto& [a, b] : Bays(length)) {
                if (b - a < 2.0F) {
                    continue;
                }
                const float middle = (a + b) * 0.5F;
                openings.push_back({middle - 0.75F, middle - 0.3F, 0.3F, head(2.6F), false});
                openings.push_back({middle + 0.3F, middle + 0.75F, 0.3F, head(2.6F), false});
            }
            break;
        case HomeWindow::Portals:
            for (const auto& [a, b] : Bays(length)) {
                const float width = std::min(1.8F, (b - a) - 1.2F);
                if (width > 0.8F) {
                    const float middle = (a + b) * 0.5F;
                    openings.push_back({middle - (width * 0.5F), middle + (width * 0.5F), 0.8F, head(2.3F), false});
                }
            }
            break;
    }
}

void Builder::ModernWindow(const Edge& edge, const Opening& opening, float s0, float s1, HomeWindow window) {
    const float y0 = slabTop_ + opening.y0;
    const float y1 = slabTop_ + opening.y1;
    const float thick = p_.wallThickness;
    switch (window) {
        case HomeWindow::FromSeed:
        case HomeWindow::Pods: {
            // A niche 0.6 m into the wall: the glass at its back in two
            // panes, the reveal lined with steel cheeks and a head, a concrete
            // sill under it standing a little out of the wall.
            constexpr float kIn = 0.6F;
            constexpr float kSteel = 0.08F;
            AddAlong(edge, s0, s1, y0, y1, -kIn - 0.03F, -kIn, PieceKind::Glass);
            const float middle = (s0 + s1) * 0.5F;
            AddAlong(edge, middle - 0.03F, middle + 0.03F, y0, y1, -kIn - 0.05F, -kIn + 0.04F, PieceKind::Frame);
            AddAlong(edge, s0, s0 + kSteel, y0, y1, -kIn, 0.0F, PieceKind::Frame);
            AddAlong(edge, s1 - kSteel, s1, y0, y1, -kIn, 0.0F, PieceKind::Frame);
            AddAlong(edge, s0, s1, y1 - kSteel, y1, -kIn, 0.0F, PieceKind::Frame);
            AddAlong(edge, s0 - 0.1F, s1 + 0.1F, y0 - 0.12F, y0, -kIn, 0.15F, PieceKind::Slab);
            break;
        }
        case HomeWindow::Bands: {
            // Dark glass in panes of about 1.5 m, a steel sill, a sunshade
            // blade over the band and a lit line under it.
            const float recess = std::min(0.12F, thick - 0.03F);
            const int panes = std::max(1, static_cast<int>((s1 - s0) / 1.5F));
            const float pane = (s1 - s0) / static_cast<float>(panes);
            for (int index = 0; index < panes; ++index) {
                const float a = s0 + (pane * static_cast<float>(index));
                AddAlong(edge, a, a + pane, y0, y1, -recess - 0.03F, -recess, PieceKind::Glass);
                if (index > 0) {
                    AddAlong(edge, a - 0.025F, a + 0.025F, y0, y1, -recess - 0.05F, -recess + 0.03F, PieceKind::Frame);
                }
            }
            AddAlong(edge, s0, s1, y0 - 0.06F, y0, -recess - 0.03F, 0.1F, PieceKind::Frame);
            AddAlong(edge, s0 - 0.3F, s1 + 0.3F, y1 + 0.08F, y1 + 0.14F, 0.0F, 0.55F, PieceKind::Louvre);
            if (p_.neon) {
                AddAlong(edge, s0, s1, y0 - 0.16F, y0 - 0.12F, 0.0F, 0.04F, PieceKind::Neon);
            }
            break;
        }
        case HomeWindow::Slits: {
            // Glass deep in the wall, the reveal lined with steel, a concrete
            // sill standing out under it.
            const float recess = std::max(0.05F, thick - 0.05F);
            AddAlong(edge, s0, s1, y0, y1, -recess - 0.03F, -recess, PieceKind::Glass);
            AddAlong(edge, s0, s0 + 0.03F, y0, y1, -recess, 0.0F, PieceKind::Frame);
            AddAlong(edge, s1 - 0.03F, s1, y0, y1, -recess, 0.0F, PieceKind::Frame);
            AddAlong(edge, s0, s1, y1 - 0.03F, y1, -recess, 0.0F, PieceKind::Frame);
            AddAlong(edge, s0 - 0.05F, s1 + 0.05F, y0 - 0.1F, y0, -recess, 0.15F, PieceKind::Slab);
            break;
        }
        case HomeWindow::Portals: {
            // A square window in a concrete frame 0.5 m deep, a transom
            // across it; one in five behind a steel shutter half down.
            constexpr float kFrame = 0.2F;
            constexpr float kDeep = 0.5F;
            const float recess = std::min(0.15F, thick - 0.03F);
            AddAlong(edge, s0, s1, y0, y1, -recess - 0.03F, -recess, PieceKind::Glass);
            const float transom = y0 + ((y1 - y0) * 0.68F);
            AddAlong(edge, s0, s1, transom - 0.03F, transom + 0.03F, -recess - 0.05F, -recess + 0.03F, PieceKind::Frame);
            AddAlong(edge, s0 - kFrame, s1 + kFrame, y1, y1 + kFrame, 0.0F, kDeep, PieceKind::Slab);
            AddAlong(edge, s0 - kFrame, s1 + kFrame, y0 - kFrame, y0, 0.0F, kDeep, PieceKind::Slab);
            AddAlong(edge, s0 - kFrame, s0, y0, y1, 0.0F, kDeep, PieceKind::Slab);
            AddAlong(edge, s1, s1 + kFrame, y0, y1, 0.0F, kDeep, PieceKind::Slab);
            const auto column = static_cast<std::uint32_t>(edge.a0 + static_cast<int>(s0)) + (edge.alongX ? 0U : 5000U) +
                                (edge.out > 0.0F ? 0U : 10000U);
            if (Hash(p_.seed, 970U + (column * 31U) + (floor_ * 7919U)) % 5U == 0U) {
                const float bottom = y0 + ((y1 - y0) * 0.45F);
                for (float y = y1 - 0.12F; y > bottom; y -= 0.12F) {
                    AddAlong(edge, s0, s1, y, y + 0.1F, 0.02F, 0.06F, PieceKind::Louvre);
                }
            }
            break;
        }
    }
}

}  // namespace mechapunk::kit
