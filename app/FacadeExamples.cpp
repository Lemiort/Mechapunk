// REQ-287
// See FacadeExamples.hpp.

#include "FacadeExamples.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <format>
#include <fstream>
#include <iterator>
#include <set>
#include <string_view>
#include <utility>

#include <glm/common.hpp>
#include <glm/geometric.hpp>

#include "KitLook.hpp"
#include "SimpleBuilding.hpp"
#include "mechapunk/sim/architect/BuildingPlan.hpp"

namespace mechapunk {
namespace {

using glm::vec3;

// Raise when mechapunk-facade-bake makes other pictures of the same walls.
constexpr int kBakeVersion = 1;
// Round a patch, in metres, what a photograph may show.
constexpr float kBeside = 1.0F;
constexpr float kBehind = 1.0F;
constexpr float kBefore = 3.0F;  // Further out stands another part of the building.

// The pieces at the patch, without those a simple building draws itself.
void TakePieces(TileExample& example, const std::vector<KitPiece>& pieces, const Facades& facades, std::uint32_t wallIndex) {
    const FacadeWall& wall = example.wall;
    const TilePatch& patch = example.patch;
    const vec3 right = glm::normalize(wall.right - wall.left);
    const float cell = glm::distance(wall.left, wall.right) / static_cast<float>(wall.cells);
    const float from = (static_cast<float>(patch.firstCell) * cell) - kBeside;
    const float to = (static_cast<float>(patch.firstCell + patch.cells) * cell) + kBeside;
    const float floor = static_cast<float>(static_cast<int>(wall.firstFloor) + patch.firstRow) * wall.floorHeight;
    const float bottom = floor - kBeside;
    const float top = floor + (static_cast<float>(patch.rows) * wall.floorHeight) + kBeside;
    std::vector<bool> loose(pieces.size(), false);
    for (const std::uint32_t pane : facades.loosePanes) {
        loose[pane] = true;
    }
    const std::vector<Mass> masses = MassingOf(example.params);
    std::vector<int> taken(pieces.size(), -1);
    for (std::size_t index = 0; index < pieces.size(); ++index) {
        const KitPiece& piece = pieces[index];
        // The wall's ways are the lot's, so a box stays one.
        const vec3 a = piece.minimum - wall.left;
        const vec3 b = piece.maximum - wall.left;
        const auto [along0, along1] = std::minmax({glm::dot(a, right), glm::dot(b, right)});
        const auto [out0, out1] = std::minmax({glm::dot(a, wall.outward), glm::dot(b, wall.outward)});
        if (loose[index] || along1 < from || along0 > to || piece.maximum.y < bottom || piece.minimum.y > top ||
            out1 < -kBehind || out1 > kBefore || HasOwnBox(example.params, masses, piece)) {
            continue;
        }
        taken[index] = static_cast<int>(example.pieces.size());
        example.pieces.push_back(piece);
    }
    for (WallPane pane : facades.panes) {
        const int column = static_cast<int>(pane.column) - patch.firstCell;
        const int row = static_cast<int>(pane.row) - patch.firstRow;
        if (pane.wall == wallIndex && column >= 0 && column < patch.cells && row >= 0 && row < patch.rows && taken[pane.piece] >= 0) {
            pane.piece = static_cast<std::uint32_t>(taken[pane.piece]);
            pane.column = static_cast<std::uint32_t>(column);
            pane.row = static_cast<std::uint32_t>(row);
            example.panes.push_back(pane);
        }
    }
}

// FNV-1a.
class Hasher {
public:
    void Add(std::string_view bytes) {
        for (const char byte : bytes) {
            // Line ends as git stores them.
            if (byte != '\r') {
                hash_ = (hash_ ^ static_cast<unsigned char>(byte)) * 1099511628211ULL;
            }
        }
        hash_ = (hash_ ^ 256U) * 1099511628211ULL;
    }
    void Add(int value) { Add(std::to_string(value)); }
    // In millimetres; compilers may differ in a last digit, so not on a half.
    void Add(float meters) { Add(static_cast<int>(std::floor((meters * 1000.0F) + 0.637F))); }
    void Add(vec3 at) {
        Add(at.x);
        Add(at.y);
        Add(at.z);
    }
    [[nodiscard]] std::string Hex() const { return std::format("{:016x}", hash_); }

private:
    std::uint64_t hash_{14695981039346656037ULL};
};

}  // namespace

TilePatch PatchOf(const FacadeWall& wall) {
    TilePatch patch{.cells = std::min(kTileCells, static_cast<int>(wall.cells))};
    int rows = static_cast<int>(wall.endFloor - wall.firstFloor);
    // The ground floor has doors: not on every floor of a tile.
    if (wall.firstFloor == 0 && rows > 1) {
        --rows;
        patch.firstRow = 1;
    }
    patch.rows = std::min(kTileCells, rows);
    patch.firstRow += (rows - patch.rows) / 2;
    patch.firstCell = (static_cast<int>(wall.cells) - patch.cells) / 2;
    return patch;
}

void ForEachExampleBuilding(bool other, const std::function<void(const KitParams&, const std::vector<KitPiece>&,
                                                                 const Facades&)>& use) {
    // Every building of the city has the same.
    const float floorHeight = PlanParamsOf(sim::Building{}).floorHeight;
    for (int index = 0; index < kLabStyles; ++index) {
        const auto style = static_cast<LabStyle>(index);
        const StyleRules& rules = RulesOf(style);
        const auto between = [other](auto low, auto high, int step, int steps) {
            const auto part = static_cast<decltype(low)>(other ? (2 * step) + 1 : 2 * step);
            return low + ((high - low) * part / static_cast<decltype(low)>(2 * steps));
        };
        for (int size = 0; size < 3; ++size) {
            for (int height = 0; height < 4; ++height) {
                for (std::uint64_t seed = 0; seed < 4; ++seed) {
                    KitParams params = DefaultsOf(style);
                    // As the city's (PlanParamsOf).
                    params.interiors = false;
                    params.floorHeight = floorHeight;
                    params.lotWidth = std::min(between(rules.minWidth, rules.maxWidth, size, 2), rules.maxWidth);
                    params.lotDepth = std::min(between(rules.minDepth, rules.maxDepth, size, 2), rules.maxDepth);
                    params.floors = std::min(between(rules.minFloors, rules.maxFloors, height, 3), rules.maxFloors);
                    params.seed = 1 + (seed * 7919) + (static_cast<std::uint64_t>(size) * 101) +
                                  (static_cast<std::uint64_t>(height) * 1009) + (other ? 500'000 : 0);
                    params = Clamped(params);
                    const std::vector<KitPiece> pieces = GenerateBuilding(params);
                    use(params, pieces, FacadesOf(params, pieces, [](std::uint32_t) { return WindowRoom::Home; }));
                }
            }
        }
    }
}

std::map<FacadeKind, TileExample> TileExamples() {
    std::map<FacadeKind, TileExample> examples;
    std::map<FacadeKind, int> scores;
    ForEachExampleBuilding(false, [&](const KitParams& params, const std::vector<KitPiece>& pieces, const Facades& facades) {
        for (std::uint32_t index = 0; index < facades.walls.size(); ++index) {
            const FacadeWall& wall = facades.walls[index];
            if (!NeedsTile(wall.kind)) {
                continue;
            }
            const TilePatch patch = PatchOf(wall);
            const int score = (patch.cells * patch.rows * 100) + std::min(static_cast<int>(wall.cells), 20);
            const FacadeKind kind = TileKindOf(wall.kind);
            if (const auto best = scores.find(kind); best == scores.end() || score > best->second) {
                scores[kind] = score;
                TileExample example{.params = params, .wall = wall, .patch = patch};
                TakePieces(example, pieces, facades, index);
                examples.insert_or_assign(kind, std::move(example));
            }
        }
    });
    return examples;
}

std::expected<std::string, std::string> FingerprintOf(const TileExample& example, const std::filesystem::path& assets) {
    Hasher hasher;
    hasher.Add(kBakeVersion);
    std::set<std::filesystem::path> files{assets / "shaders" / "InteriorWindow.fsh"};  // The panes' edges.
    const FacadeWall& wall = example.wall;
    for (const vec3 at : {wall.left, wall.right, wall.outward}) {
        hasher.Add(at);
    }
    hasher.Add(wall.floorHeight);
    for (const int number : {static_cast<int>(wall.cells), static_cast<int>(wall.firstFloor), example.patch.cells,
                             example.patch.rows, example.patch.firstCell, example.patch.firstRow}) {
        hasher.Add(number);
    }
    for (const KitPiece& piece : example.pieces) {
        hasher.Add(piece.minimum);
        hasher.Add(piece.maximum);
        const std::optional<PaintLook> paint = LookOfPaint(piece.paint);
        hasher.Add(paint ? paint->color : PieceColor(piece.kind));
        for (const int number : {static_cast<int>(piece.kind), static_cast<int>(PieceFinish(piece.kind)),
                                 static_cast<int>(PiecePattern(piece.kind)), static_cast<int>(piece.facing)}) {
            hasher.Add(number);
        }
        if (piece.ornament != Ornament::None) {
            hasher.Add(OrnamentName(piece.ornament));
            for (const char* part : {".obj", "_accent.obj", "_soft.obj", "_dark.obj"}) {
                const auto file = assets / "models" / "deco" / (std::string(OrnamentName(piece.ornament)) + part);
                if (std::filesystem::exists(file)) {
                    files.insert(file);
                }
            }
        }
    }
    for (const auto& file : files) {
        std::ifstream in(file, std::ios::binary);
        if (!in) {
            return std::unexpected(std::format("cannot read {}", file.string()));
        }
        hasher.Add(std::string{std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()});
    }
    return hasher.Hex();
}

}  // namespace mechapunk
