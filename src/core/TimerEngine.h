#pragma once

#include "Timer.h"

#include <optional>
#include <string>
#include <vector>

namespace clepsy {

struct TimerEvent {
    enum class Type { CountdownFinished, AlarmTriggered };
    Type type;
    TimerId id;
};

// Owns every timer and advances them. Pure logic: no clocks, threads or
// Win32 here, so it is fully unit-testable. The UI thread calls tick() when a
// deadline arrives (see nextDeadline) and on each repaint.
class TimerEngine {
public:
    explicit TimerEngine(const std::chrono::time_zone* tz = std::chrono::current_zone());

    TimerId addCountdown(std::wstring label, Duration duration);
    TimerId addStopwatch(std::wstring label);
    TimerId addAlarm(std::wstring label, AlarmSpec spec);
    bool remove(TimerId id);

    [[nodiscard]] Timer* find(TimerId id);
    [[nodiscard]] const Timer* find(TimerId id) const;
    [[nodiscard]] const std::vector<Timer>& timers() const { return timers_; }

    // Countdown/stopwatch: run. Alarm: arm.
    void start(TimerId id, Instant now);
    // Countdown/stopwatch: pause. Alarm: disarm.
    void pause(TimerId id, Instant now);
    void toggle(TimerId id, Instant now);
    void reset(TimerId id);
    void lap(TimerId id, Instant now);
    // Silence a ringing timer. Repeating alarms re-arm for their next occurrence.
    void dismiss(TimerId id, Instant now);
    void snooze(TimerId id, Instant now);

    // Countdown: add `delta` to the time left. A ringing countdown restarts
    // with `delta` left. The duration grows only if needed to fit.
    void addTime(TimerId id, Duration delta, Instant now);
    // Alarm: replace the schedule; an armed alarm re-arms for the new time.
    void updateAlarm(TimerId id, AlarmSpec spec, Instant now);

    // Countdown: time left (clamped at zero). Stopwatch: elapsed.
    // Alarm: time until next fire (zero if disarmed).
    [[nodiscard]] Duration displayValue(const Timer& t, Instant now) const;

    // Advance state; returns timers that just started ringing.
    std::vector<TimerEvent> tick(Instant now);

    // Earliest instant something will start ringing, for scheduling a
    // waitable timer instead of polling.
    [[nodiscard]] std::optional<Duration> timeUntilNextDeadline(Instant now) const;

    // The timer most worth surfacing in the system media flyout: the running
    // countdown closest to done, else a ringing timer, else a running
    // stopwatch, else the soonest armed alarm.
    [[nodiscard]] std::optional<TimerId> primary(Instant now) const;

private:
    TimerId add(Timer t);

    const std::chrono::time_zone* tz_;
    std::vector<Timer> timers_;
    TimerId nextId_ = 1;
};

} // namespace clepsy
