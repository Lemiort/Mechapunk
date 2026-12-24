// The runner's speed report: specs/003-simulation-speed/contracts/speed-report.md.
#include "SpeedReport.hpp"

#include <gtest/gtest.h>

#include <chrono>
#include <string>

namespace {

using namespace std::chrono_literals;
using mechapunk::MinuteKind;
using mechapunk::MinuteKindOf;
using mechapunk::SpeedReport;

// REQ-270
TEST(SpeedReport, AMinuteCountsInOneLine) {
    EXPECT_EQ(MinuteKindOf(0), MinuteKind::Midnight);
    EXPECT_EQ(MinuteKindOf(10), MinuteKind::Talks);
    EXPECT_EQ(MinuteKindOf(30), MinuteKind::HalfHour);
    EXPECT_EQ(MinuteKindOf(31), MinuteKind::Ordinary);
    EXPECT_EQ(MinuteKindOf(1410), MinuteKind::HalfHour);
    EXPECT_EQ(MinuteKindOf(1439), MinuteKind::Ordinary);
    // The kind is the minute of the day's, whatever the day.
    EXPECT_EQ(MinuteKindOf(3 * 1440), MinuteKind::Midnight);
}

// REQ-270
TEST(SpeedReport, AddsUpEachKindAndLeavesOutTheEmptyOnes) {
    SpeedReport report;
    report.Add(1, 1ms);
    report.Add(2, 3ms);
    report.Add(1440, 40ms);
    const std::string text = report.Text({.robots = 7, .buildings = 2, .stations = 1});
    EXPECT_NE(text.find("speed: 7 robots, 2 buildings, 1 stations; 3 minutes in 0.044 s"),
              std::string::npos)
        << text;
    EXPECT_NE(text.find("ordinary         2 minutes, mean 2.000 ms, worst 3.000 ms, 9.1%"),
              std::string::npos)
        << text;
    EXPECT_NE(text.find("midnight         1 minutes, mean 40.000 ms"), std::string::npos) << text;
    EXPECT_EQ(text.find("talks"), std::string::npos) << text;
    EXPECT_EQ(text.find("half hours"), std::string::npos) << text;
}

// REQ-270
TEST(SpeedReport, EachLineCarriesItsOwnMinutes) {
    SpeedReport report;
    report.Add(10, 5ms);
    report.Add(30, 7ms);
    const std::string text = report.Text({.made = 2s});
    EXPECT_NE(text.find("talks            1 minutes, mean 5.000 ms"), std::string::npos) << text;
    EXPECT_NE(text.find("half hours       1 minutes, mean 7.000 ms"), std::string::npos) << text;
    EXPECT_NE(text.find("made or loaded in 2.000 s; peak memory "), std::string::npos) << text;
}

// REQ-270
TEST(SpeedReport, ARunWithoutMinutesDividesByNothing) {
    const std::string text = SpeedReport{}.Text({});
    EXPECT_NE(text.find("0 minutes in 0.000 s"), std::string::npos) << text;
    EXPECT_EQ(text.find("nan"), std::string::npos) << text;
    EXPECT_EQ(text.find("inf"), std::string::npos) << text;
}

}  // namespace
