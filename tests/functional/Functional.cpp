#include "Functional.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <cstddef>
#include <iostream>
#include <thread>

namespace functional {

void ExpectHoldsOn(std::string_view claim, std::uint64_t seeds, std::uint64_t required,
                   const std::function<Problems(std::uint64_t seed)>& check) {
    std::vector<Problems> results(seeds);
    const std::uint64_t workers = std::max(1U, std::thread::hardware_concurrency());
    for (std::uint64_t first = 0; first < seeds; first += workers) {
        std::vector<std::jthread> batch;
        for (std::uint64_t index = first; index < std::min(seeds, first + workers); ++index) {
            batch.emplace_back([&, index] { results[index] = check(index + 1); });
        }
    }
    std::uint64_t held = 0;
    std::string failures;
    for (std::uint64_t index = 0; index < seeds; ++index) {
        if (results[index].Empty()) {
            ++held;
            continue;
        }
        failures += "  seed " + std::to_string(index + 1) + ":";
        for (const std::string& problem : results[index].Found()) {
            failures += " " + problem + ";";
        }
        failures += "\n";
    }
    std::cout << "[ CLAIM    ] " << claim << ": held on " << held << " of " << seeds
              << " seeds (needs " << required << ")\n"
              << failures;
    EXPECT_GE(held, required) << claim << "\n" << failures;
}

}  // namespace functional
