// Which minutes the simulation host makes frames of: every row of the table
// "Publishing" in specs/003-simulation-speed/data-model.md.
#include <gtest/gtest.h>

#include "PublishPolicy.hpp"

using mechapunk::PublishPolicy;

namespace {

// REQ-275
TEST(PublishPolicy, OnlyAMinuteAskedForIsPublished) {
    PublishPolicy policy;
    EXPECT_FALSE(policy.MinutePassed()) << "nobody has read the first frame yet";
    policy.FrameRead();
    EXPECT_TRUE(policy.MinutePassed());
    EXPECT_FALSE(policy.MinutePassed()) << "one reading asks for one frame";
    EXPECT_FALSE(policy.MinutePassed());
    policy.FrameRead();
    policy.FrameRead();
    EXPECT_TRUE(policy.MinutePassed());
    EXPECT_FALSE(policy.MinutePassed()) << "two readings of one frame ask once";
}

// REQ-275
TEST(PublishPolicy, AReaderThatKeepsUpGetsEveryMinute) {
    PublishPolicy policy;
    for (int minute = 0; minute != 100; ++minute) {
        policy.FrameRead();
        EXPECT_TRUE(policy.MinutePassed());
        EXPECT_FALSE(policy.FlushDue());
    }
}

// REQ-275
TEST(PublishPolicy, APauseBringsTheCurrentMinute) {
    PublishPolicy policy;
    EXPECT_FALSE(policy.HoldWorker());
    EXPECT_FALSE(policy.MinutePassed());
    policy.SetPaused(true);
    EXPECT_TRUE(policy.Paused());
    EXPECT_TRUE(policy.HoldWorker());
    EXPECT_TRUE(policy.FlushDue());
    policy.Flushed();
    EXPECT_FALSE(policy.FlushDue());
    EXPECT_TRUE(policy.Paused());
    EXPECT_TRUE(policy.HoldWorker()) << "it stays paused, as the player left it";
    policy.SetPaused(false);
    EXPECT_FALSE(policy.HoldWorker());
    EXPECT_FALSE(policy.FlushDue());
}

// REQ-275
TEST(PublishPolicy, AChangeOfSpeedHoldsTheWorkerOnlyForTheFlush) {
    PublishPolicy policy;
    EXPECT_FALSE(policy.MinutePassed());
    policy.SpeedChanged();
    EXPECT_TRUE(policy.HoldWorker());
    EXPECT_TRUE(policy.FlushDue());
    EXPECT_FALSE(policy.Paused()) << "the host's own pause is not the player's";
    // The minutes the worker was already at do not end the flush.
    EXPECT_FALSE(policy.MinutePassed());
    EXPECT_TRUE(policy.FlushDue());
    policy.Flushed();
    EXPECT_FALSE(policy.HoldWorker()) << "it runs on";
    EXPECT_FALSE(policy.Paused());
}

// REQ-275
TEST(PublishPolicy, AFlushEndsAsThePlayerLeftIt) {
    // Paused twice, and once more while the flush is due.
    PublishPolicy paused;
    paused.SpeedChanged();
    paused.SetPaused(true);
    paused.SetPaused(true);
    paused.Flushed();
    EXPECT_TRUE(paused.Paused());
    EXPECT_TRUE(paused.HoldWorker());
    // Running again before the flush came: it still comes, then the city runs.
    PublishPolicy running;
    running.SetPaused(true);
    running.SetPaused(false);
    EXPECT_FALSE(running.Paused());
    EXPECT_TRUE(running.HoldWorker());
    EXPECT_TRUE(running.FlushDue());
    running.Flushed();
    EXPECT_FALSE(running.HoldWorker());
}

// REQ-275
TEST(PublishPolicy, AStepIsAlwaysShown) {
    PublishPolicy policy;
    policy.SetPaused(true);
    policy.StepRequested();  // While the flush is due.
    EXPECT_TRUE(policy.MinutePassed());
    EXPECT_TRUE(policy.FlushDue());
    policy.Flushed();
    // Two steps before the next picture: the first is published, and the second
    // leaves the frame behind, which a paused city does not stay.
    policy.StepRequested();
    policy.StepRequested();
    EXPECT_TRUE(policy.MinutePassed());
    EXPECT_FALSE(policy.MinutePassed());
    EXPECT_TRUE(policy.CatchUpDue(false));
    policy.CaughtUp();
    EXPECT_FALSE(policy.CatchUpDue(false));
}

// Nobody read for a while: no window to draw in, or one being dragged.
// REQ-275
TEST(PublishPolicy, ALateReaderCatchesUpWhenMinutesAreLong) {
    PublishPolicy policy;
    policy.FrameRead();
    EXPECT_TRUE(policy.MinutePassed());
    EXPECT_FALSE(policy.CatchUpDue(true));
    EXPECT_FALSE(policy.MinutePassed());
    EXPECT_TRUE(policy.CatchUpDue(true));
    EXPECT_FALSE(policy.CatchUpDue(false)) << "in fast-forward the next one is near";
    policy.CaughtUp();
    EXPECT_FALSE(policy.CatchUpDue(true));
    // Catching up does not end a flush: the worker may still be running.
    policy.SpeedChanged();
    EXPECT_FALSE(policy.MinutePassed());
    policy.CaughtUp();
    EXPECT_TRUE(policy.FlushDue());
    EXPECT_TRUE(policy.HoldWorker());
}

}  // namespace
