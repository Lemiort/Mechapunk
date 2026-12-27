// The load on a thread of its own (WorkerLoad.hpp), with a load the tests hold
// back by hand.

#include <gtest/gtest.h>

#include <atomic>
#include <chrono>
#include <future>
#include <memory>
#include <stdexcept>
#include <string>
#include <thread>

#include "WorkerLoad.hpp"

using mechapunk::WorkerLoad;

namespace {

template <typename Load>
void AwaitEnd(const Load& load) {
    while (!load.Now().finished) {
        std::this_thread::sleep_for(std::chrono::milliseconds{1});
    }
}

}  // namespace

// REQ-201
TEST(WorkerLoad, TheWatcherSeesTheLatestStepAndTakesTheResult) {
    std::promise<void> reported;
    std::promise<void> goOn;
    // A result that can only be moved, as a world is.
    WorkerLoad<std::unique_ptr<int>> load([&](const auto& report) {
        report("Reading ...");
        report("Building ...");
        reported.set_value();
        goOn.get_future().wait();
        return std::make_unique<int>(7);
    });
    reported.get_future().wait();
    EXPECT_EQ(load.Now().step, "Building ...");
    EXPECT_FALSE(load.Now().finished);
    goOn.set_value();
    AwaitEnd(load);
    EXPECT_FALSE(load.Now().failed);
    EXPECT_EQ(*load.Take(), 7);
}

// REQ-201
TEST(WorkerLoad, AFailureIsThrownToTheWatcher) {
    WorkerLoad<int> load([](const auto&) -> int { throw std::runtime_error("no city"); });
    AwaitEnd(load);
    EXPECT_TRUE(load.Now().failed);
    try {
        static_cast<void>(load.Take());
        FAIL() << "nothing thrown";
    } catch (const std::runtime_error& error) {
        EXPECT_EQ(std::string{error.what()}, "no city");
    }
}

// A watcher that leaves early waits for the worker, which may still report.
// REQ-201
TEST(WorkerLoad, LeavingEarlyWaitsForTheWorker) {
    std::atomic<bool> ended{false};
    {
        const WorkerLoad<int> load([&](const auto& report) {
            std::this_thread::sleep_for(std::chrono::milliseconds{50});
            report("Late ...");
            ended = true;
            return 1;
        });
    }
    EXPECT_TRUE(ended);
}
