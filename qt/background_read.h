#pragma once

#include <atomic>
#include <memory>
#include <optional>
#include <thread>
#include <utility>

// The worker owns a result independent of the window. It never needs a Qt
// thread-pool wakeup or a message delivered from inside a Win32 filesystem call.
template<class Result>
class BackgroundRead {
    struct Completion {
        std::optional<Result> result;
        std::atomic<bool> done{false};
    };
    std::shared_ptr<Completion> completion;

public:
    bool running() const {
        return completion && !completion->done.load(std::memory_order_acquire);
    }

    template<class Read>
    bool start(Read read) {
        if (running()) return false;
        try {
            auto next = std::make_shared<Completion>();
            std::thread([next, read=std::move(read)]() mutable {
                try { next->result.emplace(read()); }
                catch (...) {} // An empty result reports a worker failure.
                next->done.store(true, std::memory_order_release);
            }).detach();
            completion = std::move(next);
        } catch (...) {
            return false;
        }
        return true;
    }

    bool take(std::optional<Result> &result) {
        if (!completion || running()) return false;
        result = std::move(completion->result);
        completion.reset();
        return true;
    }
};
