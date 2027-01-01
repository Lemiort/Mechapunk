// REQ-307
// See IntercityTrain.hpp.

#include "IntercityTrain.hpp"

#include <algorithm>
#include <cmath>
#include <initializer_list>
#include <numbers>
#include <string>

#include <glm/geometric.hpp>
#include <glm/trigonometric.hpp>

#include "Sockets.hpp"
#include "TrainLook.hpp"

namespace mechapunk {

namespace {

using glm::vec3;

constexpr vec3 kWhite{0.52F, 0.54F, 0.56F};
constexpr vec3 kBlue{0.025F, 0.07F, 0.26F};
constexpr vec3 kRed{0.7F, 0.05F, 0.04F};
constexpr vec3 kSeat{0.1F, 0.14F, 0.32F};
constexpr vec3 kUnder{0.1F, 0.1F, 0.11F};
constexpr vec3 kSteel{0.42F, 0.42F, 0.44F};
constexpr vec3 kGlass{0.16F, 0.2F, 0.24F};
constexpr vec3 kWarm{1.0F, 0.86F, 0.64F};
constexpr float kGlow = 3.0F;

// The doors of a car, from its middle toward its cab; a middle car's the same way.
constexpr std::array<float, 2> kCabDoors{3.3F, -8.5F};
constexpr std::array<float, 2> kMiddleDoors{7.0F, -7.0F};
constexpr float kDoorPlane = 1.43F;
constexpr float kDoorOut = 0.07F;
// The middles of a car's two bogies, and their axles from there.
constexpr std::array<float, 2> kCabBogies{-7.0F, 4.6F};
constexpr std::array<float, 2> kMiddleBogies{-6.0F, 6.0F};
constexpr float kAxle = 1.1F;

// The seats as intercity_nose_seats.forma and intercity_middle_seats.forma set
// them: columns across, the first row, and from row to row; and the aisle.
constexpr std::array<float, 3> kSeatColumns{-1.08F, -0.58F, 1.08F};
constexpr float kCabFirstRow = -7.0F;
constexpr float kMiddleFirstRow = -4.95F;
constexpr float kSeatRow = 1.1F;
constexpr float kAisle = 0.25F;

float RowOf(std::size_t car, std::uint32_t place) {
    return (kIntercityCars.at(car).cab ? kCabFirstRow : kMiddleFirstRow) +
           (kSeatRow * static_cast<float>(place / kSeatColumns.size()));
}

// A car's floor, on the axes its models have: forward is toward its cab.
struct CarFrame {
    vec3 floor;
    vec3 forward;
    vec3 across;
    [[nodiscard]] vec3 At(float x, float z) const { return floor + (across * x) + (forward * z); }
};

CarFrame FrameOf(const IntercityPose& pose, std::size_t car) {
    const vec3 forward = kIntercityCars.at(car).turned ? -pose.forward : pose.forward;
    return {.floor = pose.position + vec3{0.0F, kIntercityFloorMeters, 0.0F},
            .forward = forward,
            .across = {forward.z, 0.0F, -forward.x}};
}

ObjectDraw LookOf(IntercityPiece piece) {
    ObjectDraw draw{.mesh = std::string{"models/intercity/"} + IntercityPieceName(piece)};
    const auto paint = [&](vec3 color, Finish finish) {
        draw.color = color;
        draw.finish = finish;
    };
    switch (piece) {
        case IntercityPiece::Nose:
        case IntercityPiece::Door:
        case IntercityPiece::Middle: paint(kWhite, Finish::CarPaint); break;
        case IntercityPiece::NoseBand:
        case IntercityPiece::MiddleBand:
        case IntercityPiece::DoorBand: paint(kBlue, Finish::CarPaint); break;
        case IntercityPiece::NoseLine:
        case IntercityPiece::MiddleLine: paint(kRed, Finish::CarPaint); break;
        case IntercityPiece::NoseSeats:
        case IntercityPiece::MiddleSeats: paint(kSeat, Finish::Satin); break;
        case IntercityPiece::NoseUnder:
        case IntercityPiece::MiddleUnder:
        case IntercityPiece::Gangway: paint(kUnder, Finish::Matte); break;
        case IntercityPiece::NoseLights:
        case IntercityPiece::MiddleLights:
            paint(kWarm, Finish::Gloss);
            draw.glow = kWarm * kGlow;
            break;
        case IntercityPiece::NoseGlass:
        case IntercityPiece::MiddleGlass:
        case IntercityPiece::DoorGlass:
            paint(kGlass, Finish::Gloss);
            draw.glass = true;
            draw.opacity = kTrainGlassOpacity;
            draw.glow = kWarm * 0.3F;  // The lit cars behind it.
            break;
        case IntercityPiece::Lamps:
        case IntercityPiece::Count: break;
    }
    return draw;
}

Transform At(const PropFrame& frame) {
    return {.position = frame.origin, .rotationDegrees = {0.0F, frame.YawDegrees(), 0.0F}, .scale = vec3(1.0F)};
}

}  // namespace

const char* IntercityPieceName(IntercityPiece piece) {
    switch (piece) {
        case IntercityPiece::Nose: return "intercity_nose";
        case IntercityPiece::NoseBand: return "intercity_nose_band";
        case IntercityPiece::NoseLine: return "intercity_nose_line";
        case IntercityPiece::NoseGlass: return "intercity_nose_glass";
        case IntercityPiece::NoseSeats: return "intercity_nose_seats";
        case IntercityPiece::NoseUnder: return "intercity_nose_under";
        case IntercityPiece::NoseLights: return "intercity_nose_lights";
        case IntercityPiece::Middle: return "intercity_middle";
        case IntercityPiece::MiddleBand: return "intercity_middle_band";
        case IntercityPiece::MiddleLine: return "intercity_middle_line";
        case IntercityPiece::MiddleGlass: return "intercity_middle_glass";
        case IntercityPiece::MiddleSeats: return "intercity_middle_seats";
        case IntercityPiece::MiddleUnder: return "intercity_middle_under";
        case IntercityPiece::MiddleLights: return "intercity_middle_lights";
        case IntercityPiece::Door: return "intercity_door";
        case IntercityPiece::DoorBand: return "intercity_door_band";
        case IntercityPiece::DoorGlass: return "intercity_door_glass";
        case IntercityPiece::Lamps: return "intercity_lamps";
        case IntercityPiece::Gangway: return "intercity_gangway";
        case IntercityPiece::Count: break;
    }
    return "";
}

const std::vector<float>& IntercityDoors() {
    static const std::vector<float> doors = [] {
        std::vector<float> made;
        for (const IntercityCar& car : kIntercityCars) {
            for (const float door : car.cab ? kCabDoors : kMiddleDoors) {
                made.push_back(car.along + (car.turned ? -door : door));
            }
        }
        return made;
    }();
    return doors;
}

CarBox IntercityCarBox(std::size_t car) {
    const float half = (kIntercityCars.at(car).cab ? kIntercityNoseMeters : kIntercityMiddleMeters) * 0.5F;
    return {.low = {-kIntercityHalfWidthMeters, 0.0F, -half}, .high = {kIntercityHalfWidthMeters, 4.1F, half}};
}

IntercityPoses PosesOnStraight(vec3 origin, vec3 forward) {
    IntercityPoses cars;
    for (std::size_t index = 0; index < cars.size(); ++index) {
        cars.at(index) = {.position = origin + (forward * kIntercityCars.at(index).along), .forward = forward};
    }
    return cars;
}

IntercitySeat SeatOf(const IntercityPose& pose, std::size_t car, std::uint32_t place) {
    const CarFrame frame = FrameOf(pose, car);
    return {.position = frame.At(kSeatColumns.at(place % kSeatColumns.size()), RowOf(car, place)), .facing = frame.forward};
}

std::vector<vec3> WayOffTrain(const IntercityPose& pose, std::size_t car, std::uint32_t place, std::uint32_t door, vec3 out) {
    const CarFrame frame = FrameOf(pose, car);
    const float along = (kIntercityCars.at(car).cab ? kCabDoors : kMiddleDoors).at(door);
    const float side = glm::dot(out, frame.across) > 0.0F ? 1.0F : -1.0F;
    return {SeatOf(pose, car, place).position, frame.At(kAisle, RowOf(car, place)), frame.At(kAisle, along),
            frame.At(side * (kIntercityHalfWidthMeters - 0.4F), along),
            frame.At(side * (kIntercityHalfWidthMeters + 0.6F), along)};
}

std::vector<ObjectDraw> IntercityDraws(const IntercityPoses& cars, const TrainChoice& choice) {
    std::vector<ObjectDraw> draws;
    const float spin = std::fmod(choice.rolled / kWheelRadiusMeters, 2.0F * std::numbers::pi_v<float>);
    for (std::size_t index = 0; index < cars.size(); ++index) {
        using enum IntercityPiece;
        if (cars.at(index).hidden) {
            continue;
        }
        const IntercityCar& car = kIntercityCars.at(index);
        const PropFrame frame{.origin = cars.at(index).position, .forward = cars.at(index).forward};
        const auto add = [&](IntercityPiece piece, vec3 offset, bool facesBack) -> ObjectDraw& {
            ObjectDraw& draw = draws.emplace_back(LookOf(piece));
            draw.transform = At(frame.Attach({.offset = offset, .facesBack = facesBack}, 1.0F));
            return draw;
        };
        for (const IntercityPiece piece :
             car.cab ? std::initializer_list<IntercityPiece>{Nose, NoseBand, NoseLine, NoseGlass, NoseSeats, NoseUnder, NoseLights}
                     : std::initializer_list<IntercityPiece>{Middle, MiddleBand, MiddleLine, MiddleGlass, MiddleSeats,
                                                             MiddleUnder, MiddleLights}) {
            add(piece, vec3(0.0F), car.turned);
        }
        // White at the end that leads, red at the other.
        if (const CarLamps lamps = LampsOfCar(choice.lamps, !car.turned); car.cab && lamps != CarLamps::None) {
            ObjectDraw& draw = add(Lamps, vec3(0.0F), car.turned);
            draw.color = lamps == CarLamps::Head ? vec3{1.0F, 1.0F, 1.0F} : vec3{1.0F, 0.05F, 0.05F};
            draw.glow = draw.color * kGlow;
            draw.finish = Finish::Gloss;
        }
        for (const float bogie : car.cab ? kCabBogies : kMiddleBogies) {
            for (const float axle : {-kAxle, kAxle}) {
                Transform at = At(frame.Attach({.offset = {0.0F, kAxleMeters, (car.turned ? -bogie : bogie) + axle}}, 1.0F));
                at.rotationDegrees.x = glm::degrees(spin);
                draws.push_back({.mesh = "models/metro/metro_wheelset", .transform = at, .color = kSteel, .finish = Finish::Metal});
            }
        }
        // The bellows to the car behind.
        if (index + 1 < cars.size() && !cars.at(index + 1).hidden) {
            const IntercityPose& behind = cars.at(index + 1);
            const auto half = [](const IntercityCar& of) { return (of.cab ? kIntercityNoseMeters : kIntercityMiddleMeters) * 0.5F; };
            const vec3 back = frame.origin - (frame.forward * half(car));
            const vec3 front = behind.position + (behind.forward * half(kIntercityCars.at(index + 1)));
            draws.emplace_back(LookOf(Gangway)).transform =
                At({.origin = (back + front) * 0.5F, .forward = glm::normalize(frame.forward + behind.forward)});
        }
        for (const float side : {-1.0F, 1.0F}) {  // -1 the right of the way it faces, +1 the left.
            const bool opens = side < 0.0F ? choice.side == 0 : choice.side == 1;
            const float open = opens ? std::clamp(choice.doors, 0.0F, 1.0F) : 0.0F;
            const float out = kDoorPlane + (kDoorOut * std::min(open / kPlugShare, 1.0F));
            const float slide = kIntercityDoorMeters * std::max(0.0F, (open - kPlugShare) / (1.0F - kPlugShare));
            for (const float door : car.cab ? kCabDoors : kMiddleDoors) {
                const float along = car.turned ? -door : door;
                // Toward the middle of the train, where every car has wall enough.
                const vec3 at{side * out, kIntercityFloorMeters, along + (car.along + along > 0.0F ? -slide : slide)};
                add(Door, at, false);
                add(DoorBand, at, false);
                add(DoorGlass, at, false);
            }
        }
    }
    return draws;
}

TrainLamps IntercityLampsOf(const IntercityPoses& cars, const TrainChoice& choice) {
    TrainLamps lamps;
    if (choice.lamps == CarLamps::None) {
        return lamps;
    }
    for (std::size_t index = 0; index < cars.size(); ++index) {
        const IntercityCar& car = kIntercityCars.at(index);
        if (cars.at(index).hidden) {
            continue;
        }
        const PropFrame frame{.origin = cars.at(index).position, .forward = cars.at(index).forward};
        if (!car.cab) {
            lamps.saloons.push_back(frame.At({0.0F, 3.4F, 0.0F}, 1.0F));
        } else if (LampsOfCar(choice.lamps, !car.turned) == CarLamps::Head) {
            const float way = car.turned ? -1.0F : 1.0F;
            const float end = kIntercityNoseMeters * 0.5F;
            lamps.beams.push_back({.headlamp = frame.At({0.0F, 1.5F, way * (end + 0.1F)}, 1.0F),
                                   .beamTarget = frame.At({0.0F, kRailTopMeters, way * (end + kBeamMeters)}, 1.0F),
                                   .saloon = frame.At({0.0F, 3.4F, 0.0F}, 1.0F)});
        }
    }
    return lamps;
}

std::vector<ObjectDraw> IntercityDraws(vec3 origin, vec3 forward, const TrainChoice& choice) {
    return IntercityDraws(PosesOnStraight(origin, forward), choice);
}

TrainLamps IntercityLampsOf(vec3 origin, vec3 forward, const TrainChoice& choice) {
    return IntercityLampsOf(PosesOnStraight(origin, forward), choice);
}

}  // namespace mechapunk
