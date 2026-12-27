#pragma once

// One slow load on a thread of its own, watched by the thread that draws: the
// worker reports its steps, the watcher shows the latest one and takes the
// result, or the failure, at the end.

#include <exception>
#include <functional>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <thread>
#include <utility>

namespace mechapunk {

// REQ-201
template <typename Result>
class WorkerLoad {
public:
    using Report = std::function<void(std::string_view)>;

    struct Status {
        std::string step;
        bool finished{false};
        bool failed{false};
    };

    // Runs `load` at once; it is given the function to report its steps to.
    explicit WorkerLoad(std::function<Result(const Report&)> load)
        : worker_([this, load = std::move(load)] { Run(load); }) {}
    WorkerLoad(const WorkerLoad&) = delete;
    WorkerLoad& operator=(const WorkerLoad&) = delete;

    [[nodiscard]] Status Now() const {
        const std::scoped_lock lock(mutex_);
        return {.step = step_, .finished = finished_, .failed = failure_ != nullptr};
    }

    // Waits for the end, then gives the result or throws what the load threw.
    [[nodiscard]] Result Take() {
        worker_.join();
        if (failure_ != nullptr) {
            std::rethrow_exception(failure_);
        }
        return std::move(*result_);
    }

private:
    void Run(const std::function<Result(const Report&)>& load) {
        std::exception_ptr failure;
        std::optional<Result> result;
        try {
            result.emplace(load([this](std::string_view step) {
                const std::scoped_lock lock(mutex_);
                step_ = step;
            }));
        } catch (...) {
            failure = std::current_exception();
        }
        const std::scoped_lock lock(mutex_);
        result_ = std::move(result);
        failure_ = failure;
        finished_ = true;
    }

    mutable std::mutex mutex_;
    std::string step_ = "Starting ...";
    std::optional<Result> result_;
    std::exception_ptr failure_;
    bool finished_{false};
    // Last, so it is joined before what it writes to is destroyed.
    std::jthread worker_;
};

}  // namespace mechapunk
