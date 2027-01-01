// When the simulation host prepares a frame: only the minutes the game asked
// for, and the current one whenever the city stops or changes its pace.
#pragma once

#include <cstdint>
#include <utility>

namespace mechapunk {

// The states of the host's frames (specs/003-simulation-speed/data-model.md,
// "Publishing"). Reading a frame asks for the next one, so at speeds where a
// minute lasts longer than a picture every minute is made, and at higher ones no
// more than the pictures drawn. When no pictures were drawn for a while - a
// minimised window - the next one catches up. Not thread-safe: the host guards
// it.
// REQ-275
class PublishPolicy {
public:
    // The game reads the latest frame: it will want a newer one.
    void FrameRead() noexcept { asked_ = true; }
    // The player steps one minute, which must be seen.
    void StepRequested() noexcept { asked_ = true; }

    // A minute has passed. True: make a frame of it.
    [[nodiscard]] bool MinutePassed() noexcept {
        behind_ = !std::exchange(asked_, false);
        return !behind_;
    }

    // The player's own choices. After a pause or a change of speed the next
    // minute may be long in coming, so the current one is due.
    void SetPaused(bool paused) noexcept {
        paused_ = paused;
        flushDue_ = flushDue_ || paused || skip_ != Skip::None;
        skip_ = Skip::None;
    }
    void SpeedChanged() noexcept { flushDue_ = true; }

    // A skip to a robot's next event. The worker is held and takes minute after
    // minute as single steps, so it stands in the very minute of the event; then
    // the player's own pause or speed holds again. Any word on the pause ends it.
    // REQ-351
    void SkipRequested() noexcept {
        skip_ = Skip::Due;
        flushDue_ = true;
    }
    // The worker stands still and the minute it stands at is shown: true once,
    // when the first step is to be asked for.
    [[nodiscard]] bool StartSkip() noexcept {
        if (skip_ != Skip::Due) {
            return false;
        }
        skip_ = Skip::Running;
        return true;
    }
    // The minute it ends at is due like that of a pause.
    void EndSkip() noexcept {
        flushDue_ = flushDue_ || skip_ != Skip::None;
        skip_ = Skip::None;
    }
    [[nodiscard]] bool Skipping() const noexcept { return skip_ != Skip::None; }
    [[nodiscard]] bool SkipRunning() const noexcept { return skip_ == Skip::Running; }

    // The player looks at another place: no frame shows its goods yet.
    void PlaceChanged() noexcept { behind_ = true; }
    // What the player chose; never the host's own short pause for a flush.
    [[nodiscard]] bool Paused() const noexcept { return paused_; }

    // Whether the worker has to stand still: for the player or for a flush.
    [[nodiscard]] bool HoldWorker() const noexcept { return paused_ || flushDue_ || skip_ != Skip::None; }
    // Whether the current minute is wanted once the worker stands still.
    [[nodiscard]] bool FlushDue() const noexcept { return flushDue_; }
    // Whether the current minute is wanted right away, whatever the worker does:
    // minutes passed that no frame shows, and the next one is not coming soon.
    [[nodiscard]] bool CatchUpDue(bool minutesAreLong) const noexcept {
        return behind_ && skip_ == Skip::None && (paused_ || minutesAreLong);
    }
    // The current minute has been made a frame of; of a flush, while the worker
    // stood still.
    void CaughtUp() noexcept { behind_ = false; }
    void Flushed() noexcept {
        flushDue_ = false;
        behind_ = false;
    }

private:
    enum class Skip : std::uint8_t { None, Due, Running };

    bool asked_{false};
    bool behind_{false};
    bool flushDue_{false};
    bool paused_{false};
    Skip skip_{Skip::None};
};

}  // namespace mechapunk
