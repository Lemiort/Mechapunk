// REQ-283
#include "RobotPictures.hpp"

#include <spdlog/spdlog.h>

#include <algorithm>
#include <exception>
#include <expected>
#include <stdexcept>
#include <utility>

#include "Bounds.hpp"

namespace mechapunk {
namespace {

// How much taller a part must be to take a chosen one's place.
constexpr float kKeep = 1.2F;
// Pictures on their way at once: few, so that a quick look around leaves no
// long queue of pictures nobody needs any more.
constexpr std::size_t kLargestQueue = 4;
// The emissive picture's place in kRobotPictures.
constexpr std::size_t kEmissive = 3;

std::vector<std::size_t> BytesOf(const std::vector<RobotPicturePart>& parts) {
    std::vector<std::size_t> bytes;
    bytes.reserve(parts.size());
    for (const RobotPicturePart& part : parts) {
        bytes.push_back(part.fullBytes);
    }
    return bytes;
}

}  // namespace

void TallestWearers(std::span<const RobotToDraw> robots, const RobotView& view,
                    const glm::mat4& viewProjection,
                    std::span<float> heights) {
    const Frustum frustum = Frustum::FromViewProjection(viewProjection);
    for (const RobotToDraw& robot : robots) {
        RobotView sized = view;
        sized.scale *= robot.scale;
        const float height = RobotHeightPixels(sized, robot.place);
        if (height < kRobotHalfPixels) {
            continue;
        }
        const glm::vec3 center =
            robot.place + (sized.scale * sized.sphereCenter);
        const glm::vec3 reach{sized.scale * sized.sphereRadius};
        if (!frustum.Intersects({center - reach, center + reach})) {
            continue;
        }
        for (const RobotPiece& piece : robot.look) {
            float& tallest = heights[piece.part];
            tallest = std::max(tallest, height);
        }
    }
}

RobotPictureChoice::RobotPictureChoice(std::vector<std::size_t> bytes,
                                       std::size_t budget)
    : bytes_(std::move(bytes)), budget_(budget), chosen_(bytes_.size()) {}

void RobotPictureChoice::Choose(std::span<const float> heights) {
    order_.clear();
    for (std::size_t part = 0; part < bytes_.size(); ++part) {
        if (heights[part] >=
            (chosen_[part] ? kRobotHalfPixels : kRobotFullPixels)) {
            order_.push_back(part);
        }
    }
    std::ranges::stable_sort(order_, std::ranges::greater{},
                             [&](std::size_t part) {
                                 return heights[part] *
                                        (chosen_[part] ? kKeep : 1.0F);
                             });
    chosen_.assign(bytes_.size(), false);
    std::size_t taken = 0;
    std::erase_if(order_, [&](std::size_t part) {
        if (bytes_[part] > budget_ - taken) {
            return true;
        }
        taken += bytes_[part];
        chosen_[part] = true;
        return false;
    });
}

void SetRobotPicture(Material& material, std::size_t kind,
                     const std::shared_ptr<Texture2D>& texture) {
    switch (kind) {
        case 0:
            material.SetBaseColorTexture(texture);
            break;
        case 1:
            material.SetNormalTexture(texture);
            break;
        case 2:
            material.SetOcclusionTexture(texture);
            material.SetMetallicRoughnessTexture(texture);
            break;
        case kEmissive:
            material.SetEmissiveTexture(texture);
            break;
        default:
            throw std::out_of_range("A robot part has four pictures");
    }
}

RobotPictures::RobotPictures(std::filesystem::path directory,
                             std::vector<RobotPicturePart> parts,
                             std::size_t budget)
    : directory_(std::move(directory)),
      parts_(std::move(parts)),
      choice_(BytesOf(parts_), budget),
      states_(parts_.size()) {}

void RobotPictures::Put(std::size_t part, std::size_t kind,
                        const std::shared_ptr<Texture2D>& texture) {
    SetRobotPicture(*parts_[part].material, kind, texture);
    if (kind != kEmissive) {
        SetRobotPicture(*parts_[part].highlight, kind, texture);
    }
}

void RobotPictures::Load(std::size_t part, std::size_t kind) {
    const std::string path =
        (directory_ / (parts_[part].name + kRobotPictures[kind].suffix))
            .string();
    states_[part][kind] = State::Loading;
    ++loading_;
    loader_.Enqueue(
        path,
        [path, space = kRobotPictures[kind].space] {
            auto image = DecodeImage(path, space);
            if (!image) {
                throw std::runtime_error("cannot decode");
            }
            return std::move(*image);
        },
        [this, part, kind, path](
            std::expected<DecodedImage, std::exception_ptr> image) {
            --loading_;
            State& state = states_[part][kind];
            if (!image) {
                // Its half-size picture stays; it is not tried again.
                spdlog::warn("Robot picture '{}' failed", path);
                state = State::Failed;
            } else if (!choice_.Has(part)) {
                state = State::Half;
            } else {
                Put(part, kind,
                    std::make_shared<Texture2D>(std::move(*image)));
                state = State::Full;
            }
        });
}

void RobotPictures::Update(std::span<const float> heights) {
    choice_.Choose(heights);
    for (std::size_t part = 0; part < parts_.size(); ++part) {
        if (choice_.Has(part)) {
            continue;
        }
        for (std::size_t kind = 0; kind < kRobotPictures.size(); ++kind) {
            if (states_[part][kind] == State::Full) {
                Put(part, kind, parts_[part].half[kind]);
                states_[part][kind] = State::Half;
            }
        }
    }
    // One upload a frame, so none takes long.
    loader_.Poll(1);
    for (const std::size_t part : choice_.Order()) {
        for (std::size_t kind = 0; kind < kRobotPictures.size(); ++kind) {
            if (loading_ >= kLargestQueue) {
                return;
            }
            if (parts_[part].half[kind] &&
                states_[part][kind] == State::Half) {
                Load(part, kind);
            }
        }
    }
}

bool RobotPictures::Settled() const {
    return loading_ == 0 &&
           std::ranges::all_of(choice_.Order(), [this](std::size_t part) {
               for (std::size_t kind = 0; kind < kRobotPictures.size();
                    ++kind) {
                   if (parts_[part].half[kind] &&
                       states_[part][kind] == State::Half) {
                       return false;
                   }
               }
               return true;
           });
}

std::size_t RobotPictures::FullParts() const {
    return static_cast<std::size_t>(
        std::ranges::count_if(states_, [](const auto& kinds) {
            return std::ranges::contains(kinds, State::Full);
        }));
}

}  // namespace mechapunk
