// REQ-307
// See IntercityTrain.hpp.

#include "IntercityTrain.hpp"

#include <algorithm>
#include <cmath>
#include <initializer_list>
#include <numbers>
#include <string>

#include <glm/trigonometric.hpp>

#include "Sockets.hpp"
#include "TrainLook.hpp"

namespace mechapunk {

namespace {

using glm::vec3;

constexpr vec3 kWhite{0.8F, 0.82F, 0.84F};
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

std::vector<ObjectDraw> IntercityDraws(vec3 origin, vec3 forward, const TrainChoice& choice) {
    std::vector<ObjectDraw> draws;
    const PropFrame train{.origin = origin, .forward = forward};
    const auto add = [&](IntercityPiece piece, vec3 offset, bool facesBack) -> ObjectDraw& {
        ObjectDraw& draw = draws.emplace_back(LookOf(piece));
        draw.transform = At(train.Attach({.offset = offset, .facesBack = facesBack}, 1.0F));
        return draw;
    };
    const float spin = std::fmod(choice.rolled / kWheelRadiusMeters, 2.0F * std::numbers::pi_v<float>);
    for (const IntercityCar& car : kIntercityCars) {
        using enum IntercityPiece;
        const vec3 middle{0.0F, 0.0F, car.along};
        for (const IntercityPiece piece :
             car.cab ? std::initializer_list<IntercityPiece>{Nose, NoseBand, NoseLine, NoseGlass, NoseSeats, NoseUnder, NoseLights}
                     : std::initializer_list<IntercityPiece>{Middle, MiddleBand, MiddleLine, MiddleGlass, MiddleSeats,
                                                             MiddleUnder, MiddleLights}) {
            add(piece, middle, car.turned);
        }
        // White at the end that leads, red at the other.
        if (const CarLamps lamps = LampsOfCar(choice.lamps, !car.turned); car.cab && lamps != CarLamps::None) {
            ObjectDraw& draw = add(Lamps, middle, car.turned);
            draw.color = lamps == CarLamps::Head ? vec3{1.0F, 1.0F, 1.0F} : vec3{1.0F, 0.05F, 0.05F};
            draw.glow = draw.color * kGlow;
            draw.finish = Finish::Gloss;
        }
        for (const float bogie : car.cab ? kCabBogies : kMiddleBogies) {
            for (const float axle : {-kAxle, kAxle}) {
                const float along = car.along + (car.turned ? -bogie : bogie) + axle;
                Transform at = At(train.Attach({.offset = {0.0F, kAxleMeters, along}}, 1.0F));
                at.rotationDegrees.x = glm::degrees(spin);
                draws.push_back({.mesh = "models/metro/metro_wheelset", .transform = at, .color = kSteel, .finish = Finish::Metal});
            }
        }
    }
    for (std::size_t next = 1; next < kIntercityCars.size(); ++next) {
        const IntercityCar& ahead = kIntercityCars.at(next - 1);
        add(IntercityPiece::Gangway,
            {0.0F, 0.0F, ahead.along - ((ahead.cab ? kIntercityNoseMeters : kIntercityMiddleMeters) * 0.5F)}, false);
    }
    for (const float side : {-1.0F, 1.0F}) {  // -1 the right of the way it faces, +1 the left.
        const bool opens = side < 0.0F ? choice.side == 0 : choice.side == 1;
        const float open = opens ? std::clamp(choice.doors, 0.0F, 1.0F) : 0.0F;
        const float out = kDoorPlane + (kDoorOut * std::min(open / kPlugShare, 1.0F));
        const float slide = kIntercityDoorMeters * std::max(0.0F, (open - kPlugShare) / (1.0F - kPlugShare));
        for (const float door : IntercityDoors()) {
            // Toward the middle of the train, where every car has wall enough.
            const vec3 at{side * out, kIntercityFloorMeters, door + (door > 0.0F ? -slide : slide)};
            add(IntercityPiece::Door, at, false);
            add(IntercityPiece::DoorBand, at, false);
            add(IntercityPiece::DoorGlass, at, false);
        }
    }
    return draws;
}

TrainLamps IntercityLampsOf(vec3 origin, vec3 forward, const TrainChoice& choice) {
    TrainLamps lamps;
    if (choice.lamps == CarLamps::None) {
        return lamps;
    }
    const PropFrame train{.origin = origin, .forward = forward};
    for (const IntercityCar& car : kIntercityCars) {
        if (!car.cab) {
            lamps.saloons.push_back(train.At({0.0F, 3.4F, car.along}, 1.0F));
        } else if (LampsOfCar(choice.lamps, !car.turned) == CarLamps::Head) {
            const float way = car.turned ? -1.0F : 1.0F;
            const float end = kIntercityTrainMeters * 0.5F;
            lamps.beams.push_back({.headlamp = train.At({0.0F, 1.5F, way * (end + 0.1F)}, 1.0F),
                                   .beamTarget = train.At({0.0F, kRailTopMeters, way * (end + kBeamMeters)}, 1.0F),
                                   .saloon = train.At({0.0F, 3.4F, car.along}, 1.0F)});
        }
    }
    return lamps;
}

}  // namespace mechapunk
