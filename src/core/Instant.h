#pragma once

#include <chrono>

namespace clepsy {

using SteadyClock = std::chrono::steady_clock;
using Duration = std::chrono::milliseconds;
using WallTime = std::chrono::sys_seconds;

// A single observation of "now" on both clocks. Countdowns and stopwatches
// measure on the monotonic clock (immune to clock changes); alarms fire on
// wall-clock time. The engine never reads clocks itself, so tests can inject
// any instant they like.
struct Instant {
    SteadyClock::time_point steady{};
    WallTime wall{};

    static Instant now() {
        return {SteadyClock::now(),
                std::chrono::floor<std::chrono::seconds>(std::chrono::system_clock::now())};
    }

    Instant operator+(Duration d) const {
        return {steady + d, wall + std::chrono::floor<std::chrono::seconds>(d)};
    }
};

} // namespace clepsy
