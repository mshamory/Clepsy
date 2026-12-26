#pragma once

#include "Instant.h"

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace clepsy {

using TimerId = std::uint32_t;

enum class TimerKind : std::uint8_t { Countdown, Stopwatch, Alarm };

// Idle:    not started (countdown/stopwatch) or disarmed (alarm)
// Running: counting (countdown/stopwatch) or armed (alarm)
// Paused:  countdown/stopwatch halted with elapsed time kept
// Ringing: countdown reached zero or alarm time arrived; awaiting dismiss/snooze
enum class TimerState : std::uint8_t { Idle, Running, Paused, Ringing };

// Accumulates elapsed monotonic time across start/pause cycles.
class RunClock {
public:
    void start(SteadyClock::time_point now);
    void pause(SteadyClock::time_point now);
    void reset();
    // Sets the clock to `elapsed` (e.g. when loading saved state or adjusting a countdown).
    void restore(Duration elapsed, bool running, SteadyClock::time_point now);
    [[nodiscard]] Duration elapsed(SteadyClock::time_point now) const;
    [[nodiscard]] bool running() const { return running_; }

private:
    Duration accumulated_{};
    SteadyClock::time_point startedAt_{};
    bool running_ = false;
};

// Weekday bits use std::chrono::weekday::c_encoding(): bit 0 = Sunday ... bit 6 = Saturday.
// weekdays == 0 means a one-shot alarm.
struct AlarmSpec {
    int hour = 7;   // local time, 0-23
    int minute = 0; // 0-59
    std::uint8_t weekdays = 0;
    std::chrono::minutes snooze{9};
};

// Next wall-clock instant strictly after `now` at which the alarm should fire,
// evaluated in `tz`. Nonexistent local times (DST spring-forward) resolve to
// the transition instant; ambiguous ones (fall-back) to the earlier instant.
[[nodiscard]] WallTime next_occurrence(const AlarmSpec& spec, WallTime now,
                                       const std::chrono::time_zone* tz);

struct Timer {
    TimerId id = 0;
    TimerKind kind = TimerKind::Countdown;
    TimerState state = TimerState::Idle;
    std::wstring label;

    RunClock clock;                 // countdown + stopwatch
    Duration duration{};            // countdown: its own length, which only editing changes
    std::optional<Duration> stretched; // countdown: this run's length, if +1 min or a snooze changed it
    std::vector<Duration> laps;     // stopwatch lap split times (cumulative)
    AlarmSpec alarm;                // alarm
    std::optional<WallTime> nextFire; // alarm: armed fire time (incl. snooze)
    bool snoozed = false;             // alarm: nextFire is a snooze, not the schedule

    // Countdown: how long this run takes from start to ring.
    [[nodiscard]] Duration runLength() const { return stretched.value_or(duration); }
};

} // namespace clepsy
