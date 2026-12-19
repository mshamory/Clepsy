#include "Timer.h"

#include <chrono>

namespace clepsy {

void RunClock::start(SteadyClock::time_point now) {
    if (!running_) {
        startedAt_ = now;
        running_ = true;
    }
}

void RunClock::pause(SteadyClock::time_point now) {
    if (running_) {
        accumulated_ += std::chrono::duration_cast<Duration>(now - startedAt_);
        running_ = false;
    }
}

void RunClock::reset() {
    accumulated_ = {};
    running_ = false;
}

void RunClock::restore(Duration elapsed, bool running, SteadyClock::time_point now) {
    accumulated_ = elapsed < Duration{0} ? Duration{0} : elapsed;
    running_ = running;
    startedAt_ = now;
}

Duration RunClock::elapsed(SteadyClock::time_point now) const {
    if (!running_) return accumulated_;
    return accumulated_ + std::chrono::duration_cast<Duration>(now - startedAt_);
}

WallTime next_occurrence(const AlarmSpec& spec, WallTime now, const std::chrono::time_zone* tz) {
    using namespace std::chrono;
    const local_seconds localNow = tz->to_local(now);
    const local_days today = floor<days>(localNow);

    // Eight days covers "same weekday next week, but today's slot already passed".
    for (int i = 0; i <= 7; ++i) {
        const local_days day = today + days{i};
        const weekday wd{day};
        if (spec.weekdays != 0 && (spec.weekdays & (1u << wd.c_encoding())) == 0) continue;

        const local_seconds candidate = day + hours{spec.hour} + minutes{spec.minute};
        if (candidate <= localNow) continue;
        const WallTime fire = tz->to_sys(candidate, choose::earliest);
        if (fire > now) return fire;
    }
    // Unreachable for valid specs; fall back to one day out.
    return now + days{1};
}

} // namespace clepsy
