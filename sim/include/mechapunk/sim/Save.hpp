#pragma once

#include <cstdint>
#include <expected>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <string_view>

#include <glaze/json/generic.hpp>

#include "mechapunk/sim/World.hpp"

namespace mechapunk::sim {

// Save files are JSON:
//
//   { "format": "mechapunk-save", "version": 1, "gameVersion": "0.1.0",
//     "world": { ...WorldState... } }
//
// Field names, enum names and nesting of WorldState are part of the format.
// Any change to them needs a new kCurrentSaveVersion and kGameVersion, and a
// new fixture under tests/fixtures/saves.
inline constexpr std::string_view kSaveFormatName = "mechapunk-save";
// REQ-109 REQ-110
// REQ-183
// REQ-279
inline constexpr std::uint32_t kCurrentSaveVersion = 103;
// The oldest version this game still reads. Saves older than this are
// refused: the migrations that upgraded them were removed, because nobody
// keeps such saves. A format change raises this number together with
// kCurrentSaveVersion and writes no migration, so a save reads only in the
// game that wrote it; kMigrations in Save.cpp stays empty and versions between
// the two numbers are never read.
inline constexpr std::uint32_t kOldestSupportedSaveVersion = 103;
inline constexpr std::string_view kGameVersion = "0.103.0";

// Untyped JSON tree of the "world" object, which migrations edit. Keys are
// sorted and 64-bit integers are kept exactly.
using SaveDocument = glz::generic_sorted_u64;

// Upgrades the world document of a save from `fromVersion` to
// `fromVersion + 1`. Migrations work on untyped JSON so they never depend on
// the current C++ types, which may have changed many versions later.
struct Migration {
    std::uint32_t fromVersion{};
    std::string_view summary;
    std::expected<void, std::string> (*apply)(SaveDocument& world){};
};

// Migrations shipped with the game, ordered by fromVersion.
[[nodiscard]] std::span<const Migration> SaveMigrations() noexcept;

// Applies `migrations` in order to bring `world` from `fromVersion` to
// `toVersion`. Fails when a step in the chain is missing or a migration
// reports an error.
[[nodiscard]] std::expected<void, std::string> MigrateSave(
    SaveDocument& world, std::uint32_t fromVersion, std::uint32_t toVersion,
    std::span<const Migration> migrations);

[[nodiscard]] std::expected<std::string, std::string> SerializeWorld(
    const WorldState& state);
// Parses, migrates to the current version, and reads the world state. Does
// not validate it; World::FromState does.
[[nodiscard]] std::expected<WorldState, std::string> DeserializeWorld(
    std::string_view json);

// Reads the save's version from the head of its file - the caller hands a
// bounded prefix, the version standing near the top (format, version,
// gameVersion, world, in that order). Nothing when the head is not a
// Mechapunk save's or holds no readable version: the menu's pre-check
// (decision 17) asks this before Continue, and the boot's full read
// refuses what it cannot parse.
[[nodiscard]] std::optional<std::uint64_t> ParseSaveVersion(
    std::string_view head);

// Writes to a temporary file next to `path`, then renames it over `path`, so
// an interrupted save never leaves a truncated file behind.
[[nodiscard]] std::expected<void, std::string> SaveWorldToFile(
    const WorldState& state, const std::filesystem::path& path);
[[nodiscard]] std::expected<WorldState, std::string> LoadWorldFromFile(
    const std::filesystem::path& path);

}  // namespace mechapunk::sim
