#include "Migrations.hpp"
#include "mechapunk/sim/Save.hpp"

#include <array>
#include <charconv>
#include <cstdint>
#include <expected>
#include <filesystem>
#include <format>
#include <fstream>
#include <iterator>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>

#include <glaze/glaze.hpp>

#include "mechapunk/sim/Body.hpp"
#include "mechapunk/sim/City.hpp"
#include "mechapunk/sim/Guideway.hpp"
#include "mechapunk/sim/Ids.hpp"
#include "mechapunk/sim/Items.hpp"
#include "mechapunk/sim/Social.hpp"
#include "mechapunk/sim/World.hpp"

// Ids are written as plain numbers rather than {"value": n}.
template <>
struct glz::meta<mechapunk::sim::EntityId> {
    static constexpr auto value = &mechapunk::sim::EntityId::value;
};
template <>
struct glz::meta<mechapunk::sim::NodeId> {
    static constexpr auto value = &mechapunk::sim::NodeId::value;
};

// Enum names are spelled out so renaming a C++ enumerator cannot silently
// change the save format.
// REQ-153
template <>
struct glz::meta<mechapunk::sim::BuildingKind> {
    using enum mechapunk::sim::BuildingKind;
    static constexpr auto value =
        enumerate("habitat", Habitat, "workplace", Workplace, "venue", Venue, "civic", Civic);
};
// REQ-037
template <>
struct glz::meta<mechapunk::sim::BuildingStyle> {
    using enum mechapunk::sim::BuildingStyle;
    static constexpr auto value =
        enumerate("slab", Slab, "setback", Setback, "terraced", Terraced,
                  "gallery", Gallery,
                  "pointTower", PointTower, "skyscraper", Skyscraper,
                  "twinTowers", TwinTowers, "shed", Shed, "mall", Mall,
                  "miniMarket", MiniMarket, "policeStation", PoliceStation,
                  "hospital", Hospital, "warehouse", Warehouse, "factory", Factory,
                  "cinema", Cinema, "theater", Theater, "cityHall", CityHall,
                  "centralStation", CentralStation, "square", Square, "dorm", Dorm);
};
// REQ-153
template <>
struct glz::meta<mechapunk::sim::RoomKind> {
    using enum mechapunk::sim::RoomKind;
    static constexpr auto value = enumerate(
        "apartment", Apartment, "workspace", Workspace, "bar", Bar, "diner",
        Diner, "chargingBay", ChargingBay, "repairWard", RepairWard, "ward", Ward, "arcade",
        Arcade, "shop", Shop, "clinic", Clinic, "blackMarket", BlackMarket, "cinema", Cinema, "theater", Theater, "vacantStore",
        VacantStore, "policeStation", PoliceStation, "crewRoom", CrewRoom,
        "siteOffice", SiteOffice, "civicOffice", CivicOffice, "stationHall",
        StationHall, "square", Square, "customs", Customs, "courierDepot", CourierDepot);
};
template <>
struct glz::meta<mechapunk::sim::ApartmentClass> {
    using enum mechapunk::sim::ApartmentClass;
    static constexpr auto value =
        enumerate("none", None, "dorm", Dorm, "studio", Studio, "oneBedroom", OneBedroom,
                  "twoBedroom", TwoBedroom, "penthouse", Penthouse);
};
template <>
struct glz::meta<mechapunk::sim::ProjectReason> {
    using enum mechapunk::sim::ProjectReason;
    static constexpr auto value =
        enumerate("unknown", Unknown, "homesShort", HomesShort, "jobsShort", JobsShort,
                  "redevelopment", Redevelopment, "venuesShort", VenuesShort, "warehousePays", WarehousePays);
};
template <>
struct glz::meta<mechapunk::sim::ProjectKind> {
    using enum mechapunk::sim::ProjectKind;
    static constexpr auto value = enumerate("build", Build, "demolish", Demolish);
};
template <>
struct glz::meta<mechapunk::sim::BodyPart> {
    using enum mechapunk::sim::BodyPart;
    static constexpr auto value =
        enumerate("head", Head, "torso", Torso, "leftHand", LeftHand,
                  "rightHand", RightHand, "legs", Legs);
};
template <>
struct glz::meta<mechapunk::sim::HeldItem> {
    using enum mechapunk::sim::HeldItem;
    static constexpr auto value =
        enumerate("shopping", Shopping, "parcel", Parcel, "baton", Baton, "tool", Tool, "load", Load);
};
template <>
struct glz::meta<mechapunk::sim::RobotActivity> {
    using enum mechapunk::sim::RobotActivity;
    static constexpr auto value =
        enumerate("resting", Resting, "walking", Walking, "working", Working,
                  "visiting", Visiting);
};
template <>
struct glz::meta<mechapunk::sim::LiftState> {
    using enum mechapunk::sim::LiftState;
    static constexpr auto value = enumerate("idle", Idle, "standing", Standing, "moving", Moving);
};
// REQ-088
template <>
struct glz::meta<mechapunk::sim::StepKind> {
    using enum mechapunk::sim::StepKind;
    static constexpr auto value =
        enumerate("indoors", Indoors, "stairs", Stairs, "elevator", Elevator,
                  "street", Street, "stationStairs", StationStairs, "wait", Wait,
                  "ride", Ride, "transfer", Transfer, "alight", Alight);
};

template <>
struct glz::meta<mechapunk::sim::BondLevel> {
    using enum mechapunk::sim::BondLevel;
    static constexpr auto value =
        enumerate("acquaintance", Acquaintance, "friend", Friend,
                  "closeFriend", CloseFriend, "rival", Rival);
};
template <>
struct glz::meta<mechapunk::sim::Stance> {
    using enum mechapunk::sim::Stance;
    static constexpr auto value =
        enumerate("friendly", Friendly, "neutral", Neutral, "rival", Rival);
};
template <>
struct glz::meta<mechapunk::sim::MemoryKind> {
    using enum mechapunk::sim::MemoryKind;
    static constexpr auto value = enumerate(
        "becameFriends", BecameFriends, "becameCloseFriends",
        BecameCloseFriends, "driftedApart", DriftedApart, "becameRivals",
        BecameRivals, "madePeace", MadePeace, "fellBehindOnRent",
        FellBehindOnRent, "paidOffDebt", PaidOffDebt, "promoted", Promoted,
        "lostJob", LostJob, "foundJob", FoundJob, "movedUp", MovedUp,
        "evicted", Evicted, "lostFriend", LostFriend, "arrivedInCity",
        ArrivedInCity, "gotBadPart", GotBadPart, "boughtProperty",
        BoughtProperty, "soldHome", SoldHome, "tookLoan", TookLoan,
        "inherited", Inherited, "movedInTogether", MovedInTogether,
        "joinedGang", JoinedGang, "leftGang", LeftGang, "wasRobbed",
        WasRobbed, "robbedSomeone", RobbedSomeone, "arrested", Arrested,
        "arrestedSomeone", ArrestedSomeone, "injured", Injured);
};
template <>
struct glz::meta<mechapunk::sim::OrganizationKind> {
    using enum mechapunk::sim::OrganizationKind;
    static constexpr auto value = enumerate("corporation", Corporation, "bank", Bank,
                                            "centralBank", CentralBank, "government",
                                            Government);
};
template <>
struct glz::meta<mechapunk::sim::Sector> {
    using enum mechapunk::sim::Sector;
    static constexpr auto value =
        enumerate("industry", Industry, "venues", Venues, "housing", Housing, "utilities",
                  Utilities, "transit", Transit, "banking", Banking, "government",
                  Government, "delivery", Delivery);
};
template <>
struct glz::meta<mechapunk::sim::EmissionReason> {
    using enum mechapunk::sim::EmissionReason;
    static constexpr auto value =
        enumerate("founding", Founding, "newcomerSavings", NewcomerSavings, "bankRescue",
                  BankRescue, "repaid", Repaid, "interest", Interest,
                  "import", Import, "export", Export);
};
// REQ-325
template <>
struct glz::meta<mechapunk::sim::DeliveryState> {
    using enum mechapunk::sim::DeliveryState;
    static constexpr auto value = enumerate("waiting", Waiting, "collecting", Collecting, "carrying", Carrying);
};

template <>
struct glz::meta<mechapunk::sim::EventKind> {
    using enum mechapunk::sim::EventKind;
    static constexpr auto value = enumerate(
        "departed", Departed, "clockedIn", ClockedIn, "shiftEnded", ShiftEnded,
        "arrivedAtVenue", ArrivedAtVenue, "arrivedHome", ArrivedHome, "rentPaid",
        RentPaid, "rentMissed", RentMissed, "talked", Talked, "remembered",
        Remembered, "scrapped", Scrapped, "arrived", Arrived, "weatherChanged",
        WeatherChanged, "borrowed", Borrowed, "boughtProperty", BoughtProperty,
        "soldProperty", SoldProperty, "inherited", Inherited, "moneySupplyChanged",
        MoneySupplyChanged, "unitOpened", UnitOpened, "unitClosed", UnitClosed,
        "robbed", Robbed, "arrested", Arrested, "fought", Fought, "joinedGang",
        JoinedGang, "leftGang", LeftGang, "stationOpened", StationOpened, "bankFounded",
        BankFounded, "corporationFounded", CorporationFounded, "gangFormed", GangFormed,
        "redevelopment", Redevelopment, "corporationClosed", CorporationClosed);
};

// A segment's end attaches to one of a node's two sides (see Guideway.hpp);
// the names spell out which, so the graph of a saved city cannot be turned
// inside out by a rename.
template <>
struct glz::meta<mechapunk::sim::NodeSide> {
    using enum mechapunk::sim::NodeSide;
    static constexpr auto value = enumerate("a", A, "b", B);
};

// The items' enums (task P, step P2b), named by the same words Items.cpp
// shows, so a save never depends on an enumerator's number.
template <>
struct glz::meta<mechapunk::sim::ItemKind> {
    using enum mechapunk::sim::ItemKind;
    static constexpr auto value = enumerate(
        "plate", Plate, "cup", Cup, "bottle", Bottle, "meal", Meal, "snack",
        Snack, "coolant", Coolant, "battery", Battery, "wrench", Wrench,
        "welder", Welder, "scanner", Scanner, "baton", Baton, "knife", Knife,
        "pipe", Pipe, "pistol", Pistol, "bag", Bag, "parcel", Parcel,
        "bodyPart", BodyPart, "garment", Garment);
};
template <>
struct glz::meta<mechapunk::sim::Material> {
    using enum mechapunk::sim::Material;
    static constexpr auto value = enumerate("plastic", Plastic, "glass", Glass,
                                            "ceramic", Ceramic, "steel", Steel,
                                            "copper", Copper, "carbon", Carbon,
                                            "synthfood", Synthfood,
                                            "fabric", Fabric);
};
template <>
struct glz::meta<mechapunk::sim::Quality> {
    using enum mechapunk::sim::Quality;
    static constexpr auto value = enumerate("junk", Junk, "plain", Plain,
                                            "fine", Fine, "superior", Superior,
                                            "exceptional", Exceptional,
                                            "masterwork", Masterwork);
};
template <>
struct glz::meta<mechapunk::sim::ItemPlace> {
    using enum mechapunk::sim::ItemPlace;
    static constexpr auto value =
        enumerate("room", Room, "held", Held, "inside", Inside, "worn", Worn, "kept", Kept);
};
namespace mechapunk::sim {

namespace {
constexpr glz::opts kWriteOptions{.prettify = true};
// A key missing from a save means a migration was forgotten; fail loudly
// instead of silently filling in a default.
constexpr glz::opts kReadOptions{.error_on_missing_keys = true};

// Every older format was dropped (kOldestSupportedSaveVersion), so a format
// change raises that number in Save.hpp and writes nothing here; a migration
// is kept only for a version this game still reads.
constexpr std::array<Migration, 0> kMigrations{};
}  // namespace

std::span<const Migration> SaveMigrations() noexcept { return kMigrations; }

std::expected<void, std::string> MigrateSave(
    SaveDocument& world, std::uint32_t fromVersion, std::uint32_t toVersion,
    std::span<const Migration> migrations) {
    if (fromVersion > toVersion) {
        return std::unexpected(std::format(
            "Save version {} is newer than this game supports ({})",
            fromVersion, toVersion));
    }
    for (std::uint32_t version = fromVersion; version < toVersion; ++version) {
        const Migration* step = nullptr;
        for (const Migration& migration : migrations) {
            if (migration.fromVersion == version) {
                step = &migration;
                break;
            }
        }
        if (step == nullptr || step->apply == nullptr) {
            return std::unexpected(std::format(
                "No migration from save version {} to {}", version,
                version + 1));
        }
        if (auto applied = step->apply(world); !applied) {
            return std::unexpected(std::format(
                "Migration from save version {} ({}) failed: {}", version,
                step->summary, applied.error()));
        }
    }
    return {};
}

std::expected<std::string, std::string> SerializeWorld(
    const WorldState& state) {
    std::string buffer;
    const auto error = glz::write<kWriteOptions>(
        glz::obj{"format", kSaveFormatName, "version", kCurrentSaveVersion,
                 "gameVersion", kGameVersion, "world", state},
        buffer);
    if (error) {
        return std::unexpected(std::format("Cannot serialize the world: {}",
                                           glz::format_error(error)));
    }
    buffer.push_back('\n');
    return buffer;
}

std::expected<WorldState, std::string> DeserializeWorld(std::string_view json) {
    SaveDocument document;
    if (const auto error = glz::read_json(document, json)) {
        return std::unexpected(std::format("Save is not valid JSON: {}",
                                           glz::format_error(error, json)));
    }
    if (!document.is_object()) {
        return std::unexpected("Save is not a JSON object");
    }
    auto& root = document.get_object();

    const auto format = root.find("format");
    if (format == root.end() || !format->second.is_string() ||
        format->second.get_string() != kSaveFormatName) {
        return std::unexpected("Not a Mechapunk save file");
    }
    const auto version = root.find("version");
    if (version == root.end() || !version->second.is_uint64()) {
        return std::unexpected("Save has no valid version number");
    }
    const std::uint64_t saveVersion = version->second.get<std::uint64_t>();
    if (saveVersion < kOldestSupportedSaveVersion ||
        saveVersion > kCurrentSaveVersion) {
        return std::unexpected(std::format(
            "Save version {} is not supported; this game reads versions {} "
            "to {}",
            saveVersion, kOldestSupportedSaveVersion, kCurrentSaveVersion));
    }
    const auto worldEntry = root.find("world");
    if (worldEntry == root.end() || !worldEntry->second.is_object()) {
        return std::unexpected("Save has no world");
    }

    SaveDocument world = std::move(worldEntry->second);
    if (auto migrated =
            MigrateSave(world, static_cast<std::uint32_t>(saveVersion),
                        kCurrentSaveVersion, SaveMigrations());
        !migrated) {
        return std::unexpected(std::move(migrated.error()));
    }

    // Typed reading goes through text so it uses the same strict options as
    // reading a file directly.
    const auto worldJson = glz::write_json(world);
    if (!worldJson) {
        return std::unexpected(std::format("Cannot re-encode the world: {}",
                                           glz::format_error(worldJson.error())));
    }
    WorldState state;
    if (const auto error = glz::read<kReadOptions>(state, *worldJson)) {
        return std::unexpected(std::format(
            "Save world does not match version {}: {}", kCurrentSaveVersion,
            glz::format_error(error, *worldJson)));
    }
    return state;
}

std::optional<std::uint64_t> ParseSaveVersion(std::string_view head) {
    // Anchor on the format's value - the head of every Mechapunk save -
    // then the version key that follows it, and parse its number.
    const std::size_t format = head.find(kSaveFormatName);
    if (format == std::string_view::npos) {
        return std::nullopt;
    }
    constexpr std::string_view kVersionKey = "\"version\"";
    const std::size_t key = head.find(kVersionKey, format);
    if (key == std::string_view::npos) {
        return std::nullopt;
    }
    // The colon, then the number - the writer prettifies, so spaces may
    // stand around both.
    const std::string_view rest = head.substr(key + kVersionKey.length());
    const std::size_t colon = rest.find(':');
    if (colon == std::string_view::npos) {
        return std::nullopt;
    }
    std::string_view number = rest.substr(colon + 1);
    const std::size_t first = number.find_first_not_of(" \t\r\n");
    if (first == std::string_view::npos) {
        return std::nullopt;
    }
    number = number.substr(first);
    std::uint64_t version = 0;
    const std::from_chars_result parsed = std::from_chars(
        number.data(), number.data() + number.size(), version);
    if (parsed.ec != std::errc{} || parsed.ptr == number.data()) {
        return std::nullopt;
    }
    return version;
}

std::expected<void, std::string> SaveWorldToFile(
    const WorldState& state, const std::filesystem::path& path) {
    auto json = SerializeWorld(state);
    if (!json) {
        return std::unexpected(std::move(json.error()));
    }
    std::filesystem::path temporary = path;
    temporary += ".tmp";
    {
        std::ofstream file(temporary, std::ios::binary | std::ios::trunc);
        file.write(json->data(), static_cast<std::streamsize>(json->size()));
        file.close();
        if (!file) {
            std::error_code ignored;
            std::filesystem::remove(temporary, ignored);
            return std::unexpected(
                std::format("Cannot write '{}'", temporary.string()));
        }
    }
    std::error_code renameError;
    std::filesystem::rename(temporary, path, renameError);
    if (renameError) {
        std::error_code ignored;
        std::filesystem::remove(temporary, ignored);
        return std::unexpected(std::format("Cannot replace '{}': {}",
                                           path.string(),
                                           renameError.message()));
    }
    return {};
}

std::expected<WorldState, std::string> LoadWorldFromFile(
    const std::filesystem::path& path) {
    std::ifstream file(path, std::ios::binary);
    if (!file) {
        return std::unexpected(std::format("Cannot open '{}'", path.string()));
    }
    const std::string json{std::istreambuf_iterator<char>(file),
                           std::istreambuf_iterator<char>()};
    if (file.bad()) {
        return std::unexpected(std::format("Cannot read '{}'", path.string()));
    }
    return DeserializeWorld(json);
}

}  // namespace mechapunk::sim
