#pragma once

#include "Timer.h"

#include <optional>
#include <set>
#include <string>
#include <vector>

namespace clepsy {

struct TimerEvent {
    // AlarmMissed: the alarm came due more than TimerEngine::kMissedAlarmGrace ago
    // (the PC was asleep or the clock jumped). It is not rung: a repeating alarm
    // is armed for its next occurrence, a one-time alarm is turned off.
    enum class Type { CountdownFinished, AlarmTriggered, AlarmMissed };
    Type type;
    TimerId id;
};

// A moment something will ring if nobody touches Clepsy before then.
struct UpcomingRing {
    TimerId id;
    WallTime at;
};

// Owns every timer and advances them. Pure logic: no clocks, threads or
// Win32 here, so it is fully unit-testable. The UI thread calls tick() when a
// deadline arrives (see nextDeadline) and on each repaint.
class TimerEngine {
public:
    // An alarm found more than this far past its time no longer rings.
    static constexpr Duration kMissedAlarmGrace = std::chrono::minutes{15};

    explicit TimerEngine(const std::chrono::time_zone* tz = std::chrono::current_zone());

    // The local time zone changed: armed alarms move to the new local time.
    void setTimeZone(const std::chrono::time_zone* tz, Instant now);
    // The wall clock was set: re-derive armed alarms' fire times from `now`.
    // Call after tick(now), so alarms the jump went past ring (or are missed)
    // instead of being skipped. Snoozes keep their instant.
    void rescheduleAlarms(Instant now);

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
    // Snooze for `length` instead of the timer's own snooze length.
    void snooze(TimerId id, Instant now, std::chrono::minutes length);

    // Countdown: add `delta` to the time left. A ringing countdown restarts
    // with `delta` left. This run gets longer if needed to fit; the timer's own
    // length stays, and is back after a reset or dismiss.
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
    // Earliest wall-clock instant an armed alarm fires, for a wake timer.
    [[nodiscard]] std::optional<WallTime> nextAlarmFire() const;

    // Everything that will ring in the next `horizon`, soonest first and at most
    // `limit` of them: running countdowns, armed alarms and each later occurrence
    // of repeating ones. For handing over to Windows when Clepsy quits.
    [[nodiscard]] std::vector<UpcomingRing> upcomingRings(Instant now, Duration horizon, std::size_t limit) const;

    // The timer most worth surfacing in the system media flyout: the running
    // countdown closest to done, else a ringing timer, else a running
    // stopwatch, else the soonest armed alarm.
    // Of ringing ones, those in `silent` (held back by Do Not Disturb) come after the others.
    [[nodiscard]] std::optional<TimerId> primary(Instant now, const std::set<TimerId>& silent = {}) const;

    // The timer for Clepsy's own media session, which gets the media keys: one that
    // rings or runs, but not a waiting alarm. `shown` is the one there now (0: none).
    // If it has been paused it stays while nothing else runs, or always if `hold` (it
    // was paused with a media key), so the same key resumes it. Other paused timers
    // never appear: they would only take the keys from the user's music. Nor do those in
    // `silent`: a key press would dismiss something the user hasn't heard go off.
    [[nodiscard]] std::optional<TimerId> mediaTimer(Instant now, TimerId shown, bool hold,
                                                    const std::set<TimerId>& silent = {}) const;

private:
    // As primary(), but `withSilent` says whether those in `silent` count at all.
    [[nodiscard]] std::optional<TimerId> best(Instant now, const std::set<TimerId>& silent, bool withSilent) const;

    TimerId add(Timer t);

    const std::chrono::time_zone* tz_;
    std::vector<Timer> timers_;
    TimerId nextId_ = 1;
};

} // namespace clepsy
