#pragma once

// Two robots that talk, as they are seen: they turn to each other, take turns
// to speak with gestures, and answer. Who talks to whom is the simulation's;
// this only plays it, and what robots at work do in between. Pure.
// REQ-365

#include <cstdint>
#include <memory>
#include <optional>
#include <unordered_map>

#include <glm/ext/vector_float3.hpp>

#include "RobotMotion.hpp"
#include "RobotWork.hpp"

namespace mechapunk {

// What a robot last talked about to whom, by its id.
struct RobotTalk {
    std::uint64_t other{};
    double since{};  // The minute it began.
    bool first{};    // It began the talk.
    bool well{};     // It went well.
};
using RobotTalkMap = std::unordered_map<std::uint64_t, RobotTalk>;

class RobotTalks {
public:
    // Further apart robots do not show that they talk, in metres, nor one that
    // sits and has the other more than so many degrees off its front: either
    // would seem to talk to nobody. Their places are the view's, so that is
    // most pairs (tools/building_trial/Talks.cpp counts them).
    static constexpr float kNear = 3.0F;
    static constexpr float kBefore = 70.0F;
    // The gestures of one who speaks last this long (Talk in clips.glb), an
    // answer that long, in seconds.
    static constexpr double kSpeech = GestureSeconds(RobotAct::Talking);
    static constexpr double kAnswer = GestureSeconds(RobotAct::Agreeing);
    // A round of how one rests, standing and seated. Gestures begin where it does.
    static constexpr double kStandingRest = 2.5;
    static constexpr double kSeatedRest = 5.0 / 3.0;
    // How fast they turn, in degrees a second.
    static constexpr float kTurning = 200.0F;
    // The game minutes a second from which on nobody is seen to talk.
    static constexpr double kTooFast = 2.0;

    struct Seen {
        RobotAct act{};
        std::optional<float> at;  // Seconds into the clip, if it is not to choose its own.
        float yawDegrees{};
    };

    // A new picture, `seconds` of real time into the game, at minute `tick`.
    void NewPicture(double seconds, double tick, std::shared_ptr<const RobotTalkMap> talks);

    // How `robot` is seen that stands or sits at `place` (in metres), facing
    // `yawDegrees`. One that walks off turns to its way; any other act is left
    // as it is. While it does not talk it does what its `task`
    // asks, if it can end that by minute `leavesAt`. REQ-366 REQ-367 REQ-368
    [[nodiscard]] Seen Show(std::uint64_t robot, RobotAct act, const glm::vec3& place, float yawDegrees,
                            RobotTask task = RobotTask::None, double leavesAt = 0.0);

private:
    struct Figure {
        bool turnsAtOnce{};  // To the one it talks with.
        glm::vec3 place{};
        bool seated{};
        float faces{};   // The way its place faces, in degrees.
        float turned{};  // Off the way its place faces, in degrees.
        std::uint64_t picture{};  // Last seen, and since when without a break.
        std::uint64_t appeared{};
        RobotAct gesture{RobotAct::Standing};  // The one it makes, or none.
        double gestureAt{};
        std::optional<double> restsSince;  // Since its last gesture.
        std::uint64_t spokeIn{UINT64_MAX};  // The turn of its last gesture.
        std::uint64_t pair{};  // The one who began the talk it is in; 0 for none.
    };
    struct Pair {
        std::uint64_t second{};
        bool well{};
        double until{};   // The minute after which no new turn begins.
        double turnAt{};  // Seconds.
        std::uint64_t turn{};
    };

    [[nodiscard]] bool SeenNow(std::uint64_t robot) const;
    // Near enough, and whoever sits has the other before it.
    [[nodiscard]] bool Together(std::uint64_t one, std::uint64_t other) const;
    void Begin(std::uint64_t robot);
    // Whether its rest begins a new round in this picture.
    [[nodiscard]] bool RestBegins(std::uint64_t robot, const Figure& figure) const;

    std::shared_ptr<const RobotTalkMap> talks_;
    std::unordered_map<std::uint64_t, Figure> figures_;
    std::unordered_map<std::uint64_t, Pair> pairs_;  // By who began.
    double seconds_{};
    double passed_{};  // Since the last picture.
    double pace_{};    // Game minutes a second.
    double tick_{};
    bool tooFast_{};
    double fastFor_{};  // Seconds.
    std::uint64_t picture_{1};
};

}  // namespace mechapunk
