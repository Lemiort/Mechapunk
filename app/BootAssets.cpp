#include "BootAssets.hpp"

#include <spdlog/spdlog.h>

#include <array>
#include <cstddef>
#include <exception>
#include <expected>
#include <filesystem>
#include <stdexcept>
#include <string>
#include <utility>

#include "BuildingKit.hpp"
#include "ColorSpace.hpp"
#include "CentreLook.hpp"
#include "IntercityTrain.hpp"
#include "StationHall.hpp"
#include "InfraLook.hpp"
#include "Mesh.hpp"
#include "RobotStore.hpp"
#include "SignAds.hpp"
#include "TrainLook.hpp"

namespace mechapunk {
namespace {

// The pattern sets' maps, by file suffix, colour space and the member each
// lands in: the colour is sRGB, the GL normal and the packed arm are
// linear, as the renderer loads them today.
struct PatternMap {
    const char* suffix;
    ColorSpace colorSpace;
    std::optional<DecodedImage> PatternImages::*member;
};

constexpr std::array<PatternMap, 3> kPatternMaps{
    PatternMap{"_diff.jpg", ColorSpace::Srgb, &PatternImages::base},
    PatternMap{"_nor_gl.jpg", ColorSpace::Linear, &PatternImages::normal},
    PatternMap{"_arm.jpg", ColorSpace::Linear, &PatternImages::arm},
};

// Notes one failure in the boot's list: the entry for the log, and the
// warning when the file was optional, since its loss degrades one file at
// a time. A required failure is not logged here: the boot ends on the
// first one (FirstRequiredFailure) and main logs it, as today's throw
// does.
// REQ-221
void NoteBootFailure(BootAssets& assets, const std::string& path,
                     bool required, const std::exception_ptr& failure) {
    std::string reason{"unknown exception"};
    try {
        std::rethrow_exception(failure);
    } catch (const std::exception& error) {
        reason = error.what();
    } catch (...) {
    }
    assets.failures.push_back(
        BootFailure{.path = path, .reason = reason, .required = required});
    if (!required) {
        spdlog::warn("Optional asset '{}' failed ({}); degrading", path,
                     reason);
    }
}

}  // namespace

const BootFailure* BootAssets::FirstRequiredFailure() const {
    for (const BootFailure& failure : failures) {
        if (failure.required) {
            return &failure;
        }
    }
    return nullptr;
}

void BootAssets::RequireAll() const {
    if (const BootFailure* failure = FirstRequiredFailure()) {
        throw std::runtime_error(failure->path + ": " + failure->reason);
    }
}

// REQ-219
void EnqueueBootAssets(AsyncAssetLoader& loader, BootAssets& assets) {
    // A texture task: decode on a worker, throwing when the file cannot be
    // decoded so the failure reaches onDone like any other. DecodeImage
    // has already logged why.
    auto textureTask = [](const std::string& path, ColorSpace colorSpace) {
        return [path, colorSpace] {
            auto image = DecodeImage(path, colorSpace);
            if (!image) {
                throw std::runtime_error{"Unable to decode '" + path + "'"};
            }
            return *std::move(image);
        };
    };

    // One texture task whose payload lands through `store`; `required`
    // says whether its failure ends the boot. The delivered callback runs
    // from Poll, long after this function returns, so it captures only
    // what outlives the poll: the assets, which the caller declares before
    // the loader, and the copies of the path and the store.
    auto enqueueTexture = [&](const std::string& path, ColorSpace colorSpace,
                              bool required, auto store) {
        loader.Enqueue(
            path, textureTask(path, colorSpace),
            [&assets, path, required, store = std::move(store)](
                std::expected<DecodedImage, std::exception_ptr> result) {
                if (result) {
                    store(std::move(*result));
                } else {
                    NoteBootFailure(assets, path, required, result.error());
                }
            });
    };

    // One model task: import on a worker through LoadModelData, which
    // throws what the mesh path constructor has always thrown. The payload
    // lands in the store by path, or the failure is noted; `required` says
    // whether its loss ends the boot (the primitives) or degrades with the
    // warning it already drew (the city's models).
    auto enqueueModel = [&](const std::string& path, bool required) {
        loader.Enqueue(
            path, [path] { return LoadModelData(path); },
            [&assets, path, required](std::expected<ModelData, std::exception_ptr>
                                          result) {
                if (result) {
                    assets.models.emplace(path, std::move(*result));
                } else {
                    NoteBootFailure(assets, path, required, result.error());
                }
            });
    };

    // The required textures: the seven surfaces and the flat normal.
    for (const char* texture : kSurfaceTextures) {
        const std::string path{texture};
        enqueueTexture(path, ColorSpace::Srgb, true,
                       [&assets, path](DecodedImage image) {
                           assets.surfaces.emplace(path, std::move(image));
                       });
    }
    enqueueTexture(kFlatNormal, ColorSpace::Linear, true,
                   [&assets](DecodedImage image) {
                       assets.flatNormal = std::move(image);
                   });

    // The pattern sets, optional per map: the consumer wears a set whole
    // or leaves it plain, one missing map leaving just its pattern plain.
    for (const char* stem : kPatternStems) {
        const std::string prefix{std::string("textures/pbr/") + stem};
        for (const PatternMap& map : kPatternMaps) {
            const std::string path{prefix + map.suffix};
            enqueueTexture(
                path, map.colorSpace, false,
                [&assets, stem, member = map.member](DecodedImage image) {
                    (assets.patterns[stem].*member) = std::move(image);
                });
        }
    }

    // The sixteen posters, optional per file: a missing one leaves its
    // signs' glow, as today's per-file catch does.
    for (int i = 0; i < kSignAds; ++i) {
        const std::string path{std::string(kPosterDirectory) + SignAdName(i)};
        enqueueTexture(path, ColorSpace::Srgb, false,
                       [&assets, i](DecodedImage image) {
                           assets.posters.emplace(i, std::move(image));
                       });
    }

    // The interiors atlas, read as stored like the renderer loads it: a
    // missing one leaves the window panes plain glass, as today's catch does.
    enqueueTexture(kInteriorsAtlas, ColorSpace::Linear, false,
                   [&assets](DecodedImage image) {
                       assets.interiors = std::move(image);
                   });
    // REQ-319
    enqueueTexture(kHallsAtlas, ColorSpace::Linear, false,
                   [&assets](DecodedImage image) { assets.halls = std::move(image); });

    // REQ-289
    const std::string facades{kFacadeDirectory};
    loader.Enqueue(
        facades + "facades.json",
        [path = facades + "facades.json"] {
            auto tiles = ReadTileCatalogue(path);
            if (!tiles) {
                throw std::runtime_error{tiles.error()};
            }
            return *std::move(tiles);
        },
        [&assets, path = facades + "facades.json"](std::expected<TileCatalogue, std::exception_ptr> result) {
            if (result) {
                assets.facades.catalogue = std::move(*result);
            } else {
                NoteBootFailure(assets, path, false, result.error());
            }
        });
    enqueueTexture(facades + "facades_base.png", ColorSpace::Srgb, false,
                   [&assets](DecodedImage image) { assets.facades.base = std::move(image); });
    enqueueTexture(facades + "facades_surface.png", ColorSpace::Linear, false,
                   [&assets](DecodedImage image) { assets.facades.surface = std::move(image); });
    enqueueTexture(facades + "facades_panes.png", ColorSpace::Linear, false,
                   [&assets](DecodedImage image) { assets.facades.panes = std::move(image); });

    // The three primitives: required, imported on a worker like the NEE
    // demo's model tasks. LoadModelData throws what the mesh path
    // constructor has always thrown.
    for (const char* model : kPrimitiveModels) {
        enqueueModel(std::string(model), true);
    }

    // REQ-281
    assets.robots = RobotStore::Enqueue(loader, "robots");

    // The city's models, optional per file (task AH4): every ornament the
    // kit's load names (kOrnaments, OrnamentName; index 0 is None, which
    // loads no file) with its _accent, _soft and _dark variants when the file
    // exists - the check the kit's load does today moves here, to where
    // the boot names the files - the metro infrastructure and the train
    // pieces. The consumers ask the store by these same
    // paths (ModelSet.hpp, CityMassing.cpp, CityTrains.cpp): relative to
    // the working directory, models/<folder>/<name>.obj.
    for (int index = 1; index < kOrnaments; ++index) {
        const std::string name{OrnamentName(static_cast<Ornament>(index))};
        enqueueModel(ModelPath("deco", name), false);
        for (const char* variant : {"_accent", "_soft", "_dark"}) {
            const std::string path{ModelPath("deco", name + variant)};
            if (std::filesystem::exists(path)) {
                enqueueModel(path, false);
            }
        }
    }
    for (std::size_t index = 0; index < kInfraPieces; ++index) {
        const char* file = InfraPieceName(static_cast<InfraPiece>(index));
        if (file[0] != '\0') {
            enqueueModel(ModelPath("metro", file), false);
        }
    }
    for (std::size_t index = 0; index < kTrainPieces; ++index) {
        const char* file = TrainPieceName(static_cast<TrainPiece>(index));
        if (file[0] != '\0') {
            enqueueModel(ModelPath("metro", file), false);
        }
    }
    // REQ-303
    for (std::size_t index = 0; index < kCentrePieces; ++index) {
        enqueueModel(ModelPath("centre", CentrePieceName(static_cast<CentrePiece>(index))), false);
    }
    // REQ-308
    for (std::size_t index = 0; index < kStationPieces; ++index) {
        enqueueModel(ModelPath("centre", StationPieceName(static_cast<StationPiece>(index))), false);
    }
    for (std::size_t index = 0; index < kIntercityPieces; ++index) {
        enqueueModel(ModelPath("intercity", IntercityPieceName(static_cast<IntercityPiece>(index))), false);
    }
}

}  // namespace mechapunk
