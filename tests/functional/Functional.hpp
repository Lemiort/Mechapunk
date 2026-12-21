// REQ-182
// Functional tests (tests/functional): claims about whole generated cities and
// their growth, checked across a sweep of seeds rather than on one. A unit test
// (sim_tests) checks a rule on a staged scene and must hold on every seed; a
// functional claim is about what the generator and the long run make of whole
// cities, so it states how many seeds of the sweep it must hold on, and a
// failure lists every seed it failed on and why. Never pick seeds to pass.
//
// Run with \`ctest -L functional\`; the quick check skips them with
// \`ctest -LE functional\`.

#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

namespace functional {

// What one city got wrong; empty when the claim holds on it.
class Problems {
public:
    // Notes \`what\` unless \`holds\`.
    void Check(bool holds, std::string what) {
        if (!holds) {
            found_.push_back(std::move(what));
        }
    }
    [[nodiscard]] bool Empty() const { return found_.empty(); }
    [[nodiscard]] const std::vector<std::string>& Found() const { return found_; }

private:
    std::vector<std::string> found_;
};

// Checks \`claim\` on the cities of seeds 1 to \`seeds\`, several at once (each
// world is its own; the simulation keeps no shared state), prints how many it
// held on and each failing seed's problems, and expects it to hold on at least
// \`required\` of them.
void ExpectHoldsOn(std::string_view claim, std::uint64_t seeds, std::uint64_t required,
                   const std::function<Problems(std::uint64_t seed)>& check);

}  // namespace functional
