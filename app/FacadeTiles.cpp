// REQ-287
// See FacadeTiles.hpp.

#include "FacadeTiles.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <format>
#include <fstream>
#include <functional>
#include <iterator>
#include <utility>

#include <glaze/glaze.hpp>

namespace mechapunk {

// As the file has it.
struct TileEntry {
    std::string name;  // For people; not read.
    int style{};
    int kit{};
    int window{};
    int block{};
    bool shopfront{};
    bool glazed{};
    int x{};
    int y{};
    int cellsAcross{};
    int cellsUp{};
    std::string fingerprint;
};
struct TileFile {
    int version{};
    std::vector<TileEntry> tiles;
};

FacadeKind TileKindOf(FacadeKind kind) {
    kind.room = WindowRoom::Home;
    return kind;
}

std::string NameOf(const FacadeKind& kind) {
    static constexpr std::array<const char*, 9> kKits{"punched", "ribbon", "curtain", "grid", "fins", "blank", "deco", "panoramic", "louvres"};
    static constexpr std::array<const char*, 5> kWindows{"", ", pods", ", bands", ", slits", ", portals"};
    static constexpr std::array<const char*, 4> kBlocks{"", ", glass block", ", hall", ", open deck"};
    return std::format("{}: {}{}{}{}{}{}", RulesOf(kind.style).name, kKits.at(static_cast<std::size_t>(kind.kit)),
                       kWindows.at(static_cast<std::size_t>(kind.window)), kBlocks.at(static_cast<std::size_t>(kind.block)),
                       kind.shopfront ? ", shopfront" : "", kind.walkway ? ", walkway" : "", kind.glazed ? "" : ", no windows");
}

std::optional<std::uint32_t> TileCatalogue::Find(const FacadeKind& kind) const {
    const FacadeKind wanted = TileKindOf(kind);
    const auto found = std::ranges::lower_bound(tiles, wanted, {}, &Tile::kind);
    if (found == tiles.end() || found->kind != wanted) {
        return std::nullopt;
    }
    return static_cast<std::uint32_t>(found - tiles.begin());
}

std::expected<TileCatalogue, std::string> ReadTileCatalogue(const std::filesystem::path& file) {
    std::ifstream in(file, std::ios::binary);
    if (!in) {
        return std::unexpected(std::format("cannot read {}", file.string()));
    }
    const std::string json{std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
    TileFile read;
    if (const auto error = glz::read_json(read, json)) {
        return std::unexpected(std::format("{}: {}", file.string(), glz::format_error(error, json)));
    }
    if (read.version != kTileCatalogueVersion) {
        return std::unexpected(std::format("{} is of version {}, not {}", file.string(), read.version, kTileCatalogueVersion));
    }
    TileCatalogue catalogue;
    for (TileEntry& entry : read.tiles) {
        catalogue.tiles.push_back({.kind = {.style = static_cast<LabStyle>(entry.style),
                                            .kit = static_cast<FacadeKit>(entry.kit),
                                            .window = static_cast<HomeWindow>(entry.window),
                                            .room = WindowRoom::Home,
                                            .block = static_cast<MassKind>(entry.block),
                                            .shopfront = entry.shopfront,
                                            .glazed = entry.glazed},
                                   .x = entry.x,
                                   .y = entry.y,
                                   .cellsAcross = entry.cellsAcross,
                                   .cellsUp = entry.cellsUp,
                                   .fingerprint = std::move(entry.fingerprint)});
    }
    if (std::ranges::adjacent_find(catalogue.tiles, std::ranges::greater_equal{}, &Tile::kind) != catalogue.tiles.end()) {
        return std::unexpected(std::format("{}: the tiles are not sorted, or one is there twice", file.string()));
    }
    return catalogue;
}

std::expected<void, std::string> WriteTileCatalogue(const TileCatalogue& catalogue, const std::filesystem::path& file) {
    TileFile written{.version = kTileCatalogueVersion};
    for (const Tile& tile : catalogue.tiles) {
        written.tiles.push_back({.name = NameOf(tile.kind),
                                 .style = static_cast<int>(tile.kind.style),
                                 .kit = static_cast<int>(tile.kind.kit),
                                 .window = static_cast<int>(tile.kind.window),
                                 .block = static_cast<int>(tile.kind.block),
                                 .shopfront = tile.kind.shopfront,
                                 .glazed = tile.kind.glazed,
                                 .x = tile.x,
                                 .y = tile.y,
                                 .cellsAcross = tile.cellsAcross,
                                 .cellsUp = tile.cellsUp,
                                 .fingerprint = tile.fingerprint});
    }
    const auto json = glz::write<glz::opts{.prettify = true}>(written);
    std::ofstream out(file, std::ios::binary);
    if (!json || !(out << *json << '\n')) {
        return std::unexpected(std::format("cannot write {}", file.string()));
    }
    return {};
}

}  // namespace mechapunk
