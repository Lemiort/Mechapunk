// REQ-365
// See RobotTalks.hpp.
#include "RobotTalks.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

#include <glm/geometric.hpp>
#include <glm/trigonometric.hpp>

namespace mechapunk {
namespace {

// A number of the talk's own for its `turn`, always the same.
std::uint64_t Mixed(std::uint64_t pair, std::uint64_t turn) {
    std::uint64_t mixed = (pair * 0x9E3779B97F4A7C15ULL) ^ ((turn + 1U) * 0xBF58476D1CE4E5B9ULL);
    mixed ^= mixed >> 31U;
    mixed *= 0x94D049BB133111EBULL;
    return mixed ^ (mixed >> 29U);
}

// A speech, the rest it waits for, and the silence after it.
double TurnSeconds(std::uint64_t pair, std::uint64_t turn) {
    return RobotTalks::kStandingRest + RobotTalks::kSpeech + 0.3 + (static_cast<double>(Mixed(pair, turn) & 0xFFU) / 128.0);
}

// The simulation has one talk every ten minutes; it lasts two to five of them.
double TalkMinutes(std::uint64_t pair) { return 2.0 + (static_cast<double>((pair * 2654435761ULL >> 7U) & 0xFFU) / 85.0); }

// About a turn, to tell which one a talk under way has come to.
constexpr double kUsualTurn = RobotTalks::kStandingRest + RobotTalks::kSpeech + 1.3;
// The city runs fast once it has for so long: one long picture is not enough.
constexpr double kFastAfter = 0.1;

// The same direction, from -180 to 180 degrees.
float Turned(float degrees) { return std::remainder(degrees, 360.0F); }

}  // namespace

bool RobotTalks::SeenNow(std::uint64_t robot) const {
    const auto found = figures_.find(robot);
    return found != figures_.end() && found->second.picture + 1U >= picture_;
}

bool RobotTalks::Together(std::uint64_t one, std::uint64_t other) const {
    if (!SeenNow(one) || !SeenNow(other)) {
        return false;
    }
    const Figure& first = figures_.at(one);
    const Figure& second = figures_.at(other);
    const auto sees = [](const Figure& from, const Figure& to) {
        const glm::vec3 way = to.place - from.place;
        return !from.seated || std::abs(Turned(glm::degrees(std::atan2(way.x, way.z)) - from.faces)) <= kBefore;
    };
    return glm::distance(first.place, second.place) <= kNear && sees(first, second) && sees(second, first);
}

void RobotTalks::NewPicture(double seconds, double tick, std::shared_ptr<const RobotTalkMap> talks) {
    passed_ = std::max(0.0, seconds - seconds_);
    // A paused game goes on as it was.
    if (passed_ > 0.0) {
        pace_ = (tick - tick_) / passed_;
        tooFast_ = pace_ > kTooFast;
        fastFor_ = tooFast_ ? fastFor_ + passed_ : 0.0;
    }
    if (fastFor_ >= kFastAfter) {
        // Everyone stands as its place has it.
        pairs_.clear();
        figures_.clear();
    }
    seconds_ = seconds;
    tick_ = tick;
    talks_ = std::move(talks);
    ++picture_;
    std::erase_if(pairs_, [&](auto& entry) {
        auto& [first, pair] = entry;
        // Who has begun to speak ends it, even to nobody.
        if (seconds_ - pair.turnAt < TurnSeconds(first, pair.turn)) {
            return false;
        }
        if (tick_ < pair.until && !tooFast_ && Together(first, pair.second)) {
            ++pair.turn;
            pair.turnAt = seconds_;
            return false;
        }
        for (const std::uint64_t robot : {first, pair.second}) {
            if (const auto figure = figures_.find(robot); figure != figures_.end()) {
                figure->second.pair = 0;
            }
        }
        return true;
    });
    // Those not seen for a while are forgotten.
    if (picture_ % 256U == 0) {
        std::erase_if(figures_, [&](const auto& entry) { return entry.second.pair == 0 && entry.second.picture + 256U < picture_; });
    }
}

void RobotTalks::Begin(std::uint64_t robot) {
    if (talks_ == nullptr || tooFast_) {
        return;
    }
    const auto talk = talks_->find(robot);
    if (talk == talks_->end()) {
        return;
    }
    const std::uint64_t other = talk->second.other;
    const std::uint64_t first = talk->second.first ? robot : other;
    const double until = talk->second.since + TalkMinutes(first);
    if (tick_ >= until || !Together(robot, other) || figures_.at(other).pair != 0) {
        return;
    }
    Figure& one = figures_.at(robot);
    Figure& two = figures_.at(other);
    // Both have only just come into view, as on a floor that was opened: they
    // have turned to each other before, and it may be the second one's turn.
    const bool opened = one.appeared + 2U >= picture_ && two.appeared + 2U >= picture_;
    const double gone = std::max(0.0, tick_ - talk->second.since) * 60.0;
    pairs_.insert_or_assign(first, Pair{.second = first == robot ? other : robot,
                                        .well = talk->second.well,
                                        .until = until,
                                        .turnAt = seconds_,
                                        .turn = opened ? static_cast<std::uint64_t>(gone / kUsualTurn) : 0U});
    for (Figure* figure : {&one, &two}) {
        figure->pair = first;
        figure->spokeIn = UINT64_MAX;
        figure->turnsAtOnce = opened;
    }
}

bool RobotTalks::RestBegins(std::uint64_t robot, const Figure& figure) const {
    const double length = figure.seated ? kSeatedRest : kStandingRest;
    const auto at = [&](double seconds) {
        return figure.restsSince ? std::fmod(seconds - *figure.restsSince, length)
                                 : RobotClipTime(figure.seated ? RobotAct::Sitting : RobotAct::Standing, robot,
                                                 {.seconds = seconds, .clipSeconds = static_cast<float>(length)});
    };
    return passed_ > 0.0 && at(seconds_) < at(seconds_ - passed_);
}

RobotTalks::Seen RobotTalks::Show(std::uint64_t robot, RobotAct act, const glm::vec3& place, float yawDegrees, RobotTask task,
                                  double leavesAt) {
    Seen seen{.act = act, .yawDegrees = yawDegrees};
    const float most = kTurning * static_cast<float>(passed_);
    if (act != RobotAct::Standing && act != RobotAct::Sitting) {
        if (const auto left = figures_.find(robot); left != figures_.end()) {
            Figure& figure = left->second;
            figure.gesture = RobotAct::Standing;
            figure.restsSince.reset();
            figure.turned = act == RobotAct::Lying ? 0.0F : figure.turned - std::clamp(figure.turned, -most, most);
            seen.yawDegrees += figure.turned;
        }
        return seen;
    }
    const bool known = SeenNow(robot);
    Figure& figure = figures_[robot];
    const bool seated = act == RobotAct::Sitting;
    if (!known) {
        figure = Figure{.appeared = picture_, .pair = figure.pair};
    } else if (figure.seated != seated) {
        figure.gesture = RobotAct::Standing;
        figure.restsSince.reset();
    }
    figure.place = place;
    figure.seated = seated;
    figure.faces = yawDegrees;
    figure.picture = picture_;
    if (figure.pair == 0) {
        Begin(robot);
    }
    // A gesture is made to its end, and the rest goes on from its beginning.
    bool ended = false;
    if (figure.gesture != RobotAct::Standing) {
        const double length = GestureSeconds(figure.gesture);
        if (seconds_ - figure.gestureAt >= length) {
            figure.restsSince = figure.gestureAt + length;
            figure.gesture = RobotAct::Standing;
            ended = true;
        }
    }
    float turn = 0.0F;
    if (const auto found = pairs_.find(figure.pair); figure.pair != 0 && found != pairs_.end()) {
        Pair& pair = found->second;
        const bool first = robot == figure.pair;
        const std::uint64_t other = first ? pair.second : figure.pair;
        const bool together = Together(robot, other);
        // Who is at work finishes what it does, and only then they talk.
        const bool busy = IsPastime(figure.gesture);
        const bool otherBusy = IsPastime(figures_.at(other).gesture);
        if (busy) {
            pair.turnAt = seconds_;
        }
        const glm::vec3 way = figures_.at(other).place - place;
        // Left alone, it ends what it says and turns back.
        if (!seated && !busy && !otherBusy && (together || figure.gesture != RobotAct::Standing) && std::hypot(way.x, way.z) > 0.05F) {
            turn = Turned(glm::degrees(std::atan2(way.x, way.z)) - yawDegrees);
        }
        if (figure.turnsAtOnce && !busy && !otherBusy) {
            figure.turned = turn;
            figure.turnsAtOnce = false;
        }
        const double since = seconds_ - pair.turnAt;
        const bool speaks = first == (pair.turn % 2U == 0);
        // Two speeches in five are answered, by one that stands, near their end.
        const bool answers = !speaks && !seated && Mixed(figure.pair, pair.turn) % 5U < 2U && since >= kSpeech - kAnswer &&
                             since < kSpeech;
        if (together && !otherBusy && figure.gesture == RobotAct::Standing && figure.spokeIn != pair.turn && (answers || (speaks && since < kStandingRest + 0.1)) &&
            (ended || RestBegins(robot, figure))) {
            figure.gesture = speaks ? (seated ? RobotAct::TalkingSeated : RobotAct::Talking)
                                    : (pair.well ? RobotAct::Agreeing : RobotAct::Refusing);
            figure.gestureAt = seconds_;
            figure.spokeIn = pair.turn;
        }
    }
    // REQ-366 REQ-367 REQ-368
    if (figure.pair == 0 && figure.gesture == RobotAct::Standing && std::abs(figure.turned) < 1.0F && !tooFast_ &&
        seated == IsSeated(task) && RestBegins(robot, figure)) {
        // Nobody is torn from what it does: a little longer, as the clock is rough.
        const auto next = NextPastime(task, robot, static_cast<std::uint64_t>(seconds_));
        if (next && tick_ + (GestureSeconds(*next) * pace_ * 1.2) < leavesAt) {
            figure.gesture = *next;
            figure.gestureAt = seconds_;
        }
    }
    if (figure.gesture != RobotAct::Standing) {
        seen.act = figure.gesture;
        seen.at = static_cast<float>(seconds_ - figure.gestureAt);
    } else if (figure.restsSince) {
        seen.at = static_cast<float>(std::fmod(seconds_ - *figure.restsSince, seated ? kSeatedRest : kStandingRest));
    }
    figure.turned = Turned(figure.turned + std::clamp(Turned(turn - figure.turned), -most, most));
    seen.yawDegrees = yawDegrees + figure.turned;
    return seen;
}

}  // namespace mechapunk
