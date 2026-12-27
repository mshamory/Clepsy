#include "TimerEngine.h"

#include <algorithm>

namespace clepsy {

using std::chrono::duration_cast;

TimerEngine::TimerEngine(const std::chrono::time_zone* tz) : tz_(tz) {}

void TimerEngine::setTimeZone(const std::chrono::time_zone* tz, Instant now) {
    if (!tz || tz == tz_) return;
    tz_ = tz;
    rescheduleAlarms(now);
}

void TimerEngine::rescheduleAlarms(Instant now) {
    for (Timer& t : timers_)
        if (t.kind == TimerKind::Alarm && t.state == TimerState::Running && !t.snoozed)
            t.nextFire = next_occurrence(t.alarm, now.wall, tz_);
}

TimerId TimerEngine::add(Timer t) {
    t.id = nextId_++;
    timers_.push_back(std::move(t));
    return timers_.back().id;
}

TimerId TimerEngine::addCountdown(std::wstring label, Duration duration) {
    Timer t;
    t.kind = TimerKind::Countdown;
    t.label = std::move(label);
    t.duration = duration;
    return add(std::move(t));
}

TimerId TimerEngine::addStopwatch(std::wstring label) {
    Timer t;
    t.kind = TimerKind::Stopwatch;
    t.label = std::move(label);
    return add(std::move(t));
}

TimerId TimerEngine::addAlarm(std::wstring label, AlarmSpec spec) {
    Timer t;
    t.kind = TimerKind::Alarm;
    t.label = std::move(label);
    t.alarm = spec;
    return add(std::move(t));
}

bool TimerEngine::remove(TimerId id) {
    return std::erase_if(timers_, [id](const Timer& t) { return t.id == id; }) > 0;
}

Timer* TimerEngine::find(TimerId id) {
    auto it = std::ranges::find(timers_, id, &Timer::id);
    return it == timers_.end() ? nullptr : &*it;
}

const Timer* TimerEngine::find(TimerId id) const {
    auto it = std::ranges::find(timers_, id, &Timer::id);
    return it == timers_.end() ? nullptr : &*it;
}

void TimerEngine::start(TimerId id, Instant now) {
    Timer* t = find(id);
    if (!t || t->state == TimerState::Running || t->state == TimerState::Ringing) return;
    if (t->kind == TimerKind::Alarm) {
        t->nextFire = next_occurrence(t->alarm, now.wall, tz_);
        t->snoozed = false;
    } else {
        if (t->kind == TimerKind::Countdown && t->clock.elapsed(now.steady) >= t->runLength()) {
            t->clock.reset(); // restarting a finished countdown starts over
            t->stretched.reset();
        }
        t->clock.start(now.steady);
    }
    t->state = TimerState::Running;
}

void TimerEngine::pause(TimerId id, Instant now) {
    Timer* t = find(id);
    if (!t || t->state != TimerState::Running) return;
    if (t->kind == TimerKind::Alarm) {
        t->nextFire.reset();
        t->snoozed = false;
        t->state = TimerState::Idle;
    } else {
        t->clock.pause(now.steady);
        t->state = TimerState::Paused;
    }
}

void TimerEngine::toggle(TimerId id, Instant now) {
    const Timer* t = find(id);
    if (!t) return;
    switch (t->state) {
    case TimerState::Running: pause(id, now); break;
    case TimerState::Ringing: dismiss(id, now); break;
    default: start(id, now); break;
    }
}

void TimerEngine::reset(TimerId id) {
    Timer* t = find(id);
    if (!t) return;
    t->clock.reset();
    t->stretched.reset();
    t->laps.clear();
    t->nextFire.reset();
    t->snoozed = false;
    t->state = TimerState::Idle;
}

void TimerEngine::lap(TimerId id, Instant now) {
    Timer* t = find(id);
    if (!t || t->kind != TimerKind::Stopwatch) return;
    const Duration e = t->clock.elapsed(now.steady);
    if (e <= Duration{0}) return; // nothing to mark yet
    t->laps.push_back(e);
}

void TimerEngine::addTime(TimerId id, Duration delta, Instant now) {
    Timer* t = find(id);
    if (!t || t->kind != TimerKind::Countdown || delta <= Duration{0}) return;
    if (t->state == TimerState::Ringing) {
        t->stretched.reset(); // a fresh run, of the timer's own length if that is enough
        if (delta > t->duration) t->stretched = delta;
        t->clock.restore(t->runLength() - delta, true, now.steady);
        t->state = TimerState::Running;
        return;
    }
    const Duration elapsed = t->clock.elapsed(now.steady);
    if (elapsed >= delta) {
        t->clock.restore(elapsed - delta, t->clock.running(), now.steady);
    } else {
        t->stretched = t->runLength() + delta - elapsed;
        t->clock.restore(Duration{0}, t->clock.running(), now.steady);
    }
}

void TimerEngine::updateAlarm(TimerId id, AlarmSpec spec, Instant now) {
    Timer* t = find(id);
    if (!t || t->kind != TimerKind::Alarm) return;
    t->alarm = spec;
    if (t->state == TimerState::Running) {
        t->nextFire = next_occurrence(spec, now.wall, tz_);
        t->snoozed = false;
    }
}

void TimerEngine::dismiss(TimerId id, Instant now) {
    Timer* t = find(id);
    if (!t || t->state != TimerState::Ringing) return;
    t->snoozed = false;
    if (t->kind == TimerKind::Alarm && t->alarm.weekdays != 0) {
        t->nextFire = next_occurrence(t->alarm, now.wall, tz_);
        t->state = TimerState::Running;
    } else {
        t->clock.reset();
        t->stretched.reset();
        t->nextFire.reset();
        t->state = TimerState::Idle;
    }
}

void TimerEngine::snooze(TimerId id, Instant now) {
    if (const Timer* t = find(id)) snooze(id, now, t->alarm.snooze);
}

void TimerEngine::snooze(TimerId id, Instant now, std::chrono::minutes length) {
    Timer* t = find(id);
    if (!t || t->state != TimerState::Ringing) return;
    if (t->kind == TimerKind::Alarm) {
        t->nextFire = now.wall + length;
        t->snoozed = true;
        t->state = TimerState::Running;
    } else {
        // Countdown snooze: extend by the snooze length from now.
        t->clock.reset();
        t->stretched = duration_cast<Duration>(length);
        t->clock.start(now.steady);
        t->state = TimerState::Running;
    }
}

Duration TimerEngine::displayValue(const Timer& t, Instant now) const {
    switch (t.kind) {
    case TimerKind::Countdown:
        return std::max(Duration{0}, t.runLength() - t.clock.elapsed(now.steady));
    case TimerKind::Stopwatch:
        return t.clock.elapsed(now.steady);
    case TimerKind::Alarm:
        if (!t.nextFire || *t.nextFire <= now.wall) return Duration{0};
        return duration_cast<Duration>(*t.nextFire - now.wall);
    }
    return Duration{0};
}

std::vector<TimerEvent> TimerEngine::tick(Instant now) {
    std::vector<TimerEvent> events;
    for (Timer& t : timers_) {
        if (t.state != TimerState::Running) continue;
        if (t.kind == TimerKind::Countdown && t.clock.elapsed(now.steady) >= t.runLength()) {
            t.clock.pause(now.steady);
            t.state = TimerState::Ringing;
            events.push_back({TimerEvent::Type::CountdownFinished, t.id});
        } else if (t.kind == TimerKind::Alarm && t.nextFire && *t.nextFire <= now.wall) {
            if (now.wall - *t.nextFire > kMissedAlarmGrace) {
                t.snoozed = false;
                if (t.alarm.weekdays != 0) {
                    t.nextFire = next_occurrence(t.alarm, now.wall, tz_);
                } else {
                    t.nextFire.reset();
                    t.state = TimerState::Idle;
                }
                events.push_back({TimerEvent::Type::AlarmMissed, t.id});
            } else {
                t.state = TimerState::Ringing;
                events.push_back({TimerEvent::Type::AlarmTriggered, t.id});
            }
        }
    }
    return events;
}

std::optional<Duration> TimerEngine::timeUntilNextDeadline(Instant now) const {
    std::optional<Duration> best;
    for (const Timer& t : timers_) {
        if (t.state != TimerState::Running || t.kind == TimerKind::Stopwatch) continue;
        const Duration d = displayValue(t, now);
        if (!best || d < *best) best = d;
    }
    return best;
}

std::optional<WallTime> TimerEngine::nextAlarmFire() const {
    std::optional<WallTime> best;
    for (const Timer& t : timers_)
        if (t.kind == TimerKind::Alarm && t.state == TimerState::Running && t.nextFire && (!best || *t.nextFire < *best))
            best = t.nextFire;
    return best;
}

std::vector<UpcomingRing> TimerEngine::upcomingRings(Instant now, Duration horizon, std::size_t limit) const {
    using std::chrono::seconds;
    const WallTime end = now.wall + duration_cast<seconds>(horizon);
    std::vector<UpcomingRing> rings;
    for (const Timer& t : timers_) {
        if (t.kind == TimerKind::Countdown && t.state == TimerState::Running) {
            const WallTime at = now.wall + std::chrono::ceil<seconds>(displayValue(t, now));
            if (at <= end) rings.push_back({t.id, at});
        } else if (t.kind == TimerKind::Alarm) {
            // Ringing now: quitting answers it, so only a repeating alarm rings again.
            std::optional<WallTime> at;
            if (t.state == TimerState::Running) at = t.nextFire;
            else if (t.state == TimerState::Ringing && t.alarm.weekdays != 0) at = next_occurrence(t.alarm, now.wall, tz_);
            for (std::size_t n = 0; at && *at <= end && n < limit; ++n) {
                rings.push_back({t.id, *at});
                if (t.alarm.weekdays == 0) break;
                at = next_occurrence(t.alarm, *at, tz_);
            }
        }
    }
    std::ranges::stable_sort(rings, {}, &UpcomingRing::at);
    if (rings.size() > limit) rings.resize(limit);
    return rings;
}

std::optional<TimerId> TimerEngine::primary(Instant now, const std::set<TimerId>& silent) const {
    return best(now, silent, true);
}

std::optional<TimerId> TimerEngine::best(Instant now, const std::set<TimerId>& silent, bool withSilent) const {
    const Timer* best = nullptr;
    auto rank = [&](const Timer& t) {
        if (t.state == TimerState::Ringing) return !silent.contains(t.id) ? 0 : withSilent ? 1 : 99;
        if (t.state != TimerState::Running) return 99;
        switch (t.kind) {
        case TimerKind::Countdown: return 2;
        case TimerKind::Stopwatch: return 3;
        case TimerKind::Alarm: return 4;
        }
        return 99;
    };
    for (const Timer& t : timers_) {
        const int r = rank(t);
        if (r == 99) continue;
        if (!best || r < rank(*best) ||
            (r == rank(*best) && t.kind != TimerKind::Stopwatch &&
             displayValue(t, now) < displayValue(*best, now))) {
            best = &t;
        }
    }
    if (!best) return std::nullopt;
    return best->id;
}

std::optional<TimerId> TimerEngine::mediaTimer(Instant now, TimerId shown, bool hold,
                                               const std::set<TimerId>& silent) const {
    const auto active = best(now, silent, false);
    const Timer* t = active ? find(*active) : nullptr;
    if (t && t->state == TimerState::Ringing) return active;
    const Timer* was = shown ? find(shown) : nullptr;
    const bool paused = was && was->state == TimerState::Paused;
    if (paused && hold) return shown;
    if (t && t->kind != TimerKind::Alarm) return active;
    if (paused) return shown;
    return std::nullopt;
}

} // namespace clepsy
