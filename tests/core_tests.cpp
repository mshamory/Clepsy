// Minimal self-contained test runner; swap for Catch2/GoogleTest once the
// suite grows (see docs/PLAN.md, milestone M1).
#include "core/Format.h"
#include "core/TimerEngine.h"

#include <cstdio>
#include <functional>
#include <vector>

using namespace clepsy;
using namespace std::chrono;
using namespace std::chrono_literals;

namespace {

int g_failures = 0;
struct Case { const char* name; std::function<void()> fn; };
std::vector<Case>& registry() { static std::vector<Case> r; return r; }
struct Reg { Reg(const char* n, std::function<void()> f) { registry().push_back({n, std::move(f)}); } };

#define TEST(name) static void name(); static Reg reg_##name(#name, name); static void name()
#define CHECK(expr)                                                                   \
    do {                                                                              \
        if (!(expr)) {                                                                \
            std::printf("  FAIL %s:%d: %s\n", __FILE__, __LINE__, #expr);             \
            ++g_failures;                                                             \
        }                                                                             \
    } while (0)

// 2026-12-17 08:00:00 UTC, a Thursday.
Instant t0() {
    return {SteadyClock::time_point{} + 1000h, sys_days{2026y / December / 17} + 8h};
}

const time_zone* utc() { return locate_zone("UTC"); }

} // namespace

TEST(countdown_runs_pauses_and_rings) {
    TimerEngine e(utc());
    auto now = t0();
    auto id = e.addCountdown(L"Tea", 3min);
    e.start(id, now);
    CHECK(e.displayValue(*e.find(id), now + 1min) == 2min);

    e.pause(id, now + 1min);
    CHECK(e.displayValue(*e.find(id), now + 10min) == 2min); // paused time doesn't count
    e.start(id, now + 10min);

    CHECK(e.tick(now + 11min).empty());
    auto ev = e.tick(now + 12min);
    CHECK(ev.size() == 1 && ev[0].type == TimerEvent::Type::CountdownFinished);
    CHECK(e.find(id)->state == TimerState::Ringing);

    e.dismiss(id, now + 12min);
    CHECK(e.find(id)->state == TimerState::Idle);
    CHECK(e.displayValue(*e.find(id), now + 12min) == 3min);
}

TEST(stopwatch_laps) {
    TimerEngine e(utc());
    auto now = t0();
    auto id = e.addStopwatch(L"Run");
    e.start(id, now);
    e.lap(id, now + 65s);
    e.lap(id, now + 130s);
    const Timer* t = e.find(id);
    CHECK(t->laps.size() == 2 && t->laps[1] == 130s);
    CHECK(e.tick(now + 24h).empty()); // stopwatches never ring
}

TEST(one_shot_alarm_fires_once) {
    TimerEngine e(utc());
    auto now = t0(); // 08:00
    auto id = e.addAlarm(L"Standup", {.hour = 9, .minute = 30});
    e.start(id, now);
    CHECK(e.displayValue(*e.find(id), now) == 90min);
    CHECK(e.timeUntilNextDeadline(now) == 90min);

    auto ev = e.tick(now + 90min);
    CHECK(ev.size() == 1 && ev[0].type == TimerEvent::Type::AlarmTriggered);
    e.dismiss(id, now + 91min);
    CHECK(e.find(id)->state == TimerState::Idle);
}

TEST(repeating_alarm_rearms_and_skips_days) {
    TimerEngine e(utc());
    auto now = t0(); // Thursday 08:00
    const std::uint8_t monday = 1u << Monday.c_encoding();
    auto id = e.addAlarm(L"Gym", {.hour = 6, .minute = 0, .weekdays = monday});
    e.start(id, now);
    // Next Monday 06:00 = 2026-12-21.
    CHECK(*e.find(id)->nextFire == sys_days{2026y / December / 21} + 6h);

    auto fire = Instant{now.steady, *e.find(id)->nextFire};
    CHECK(e.tick(fire).size() == 1);
    e.dismiss(id, fire);
    CHECK(e.find(id)->state == TimerState::Running);
    CHECK(*e.find(id)->nextFire == sys_days{2026y / December / 28} + 6h);
}

TEST(alarm_snooze) {
    TimerEngine e(utc());
    auto now = t0();
    auto id = e.addAlarm(L"Wake", {.hour = 8, .minute = 1});
    e.start(id, now);
    e.tick(now + 1min);
    e.snooze(id, now + 1min);
    CHECK(e.find(id)->state == TimerState::Running);
    CHECK(e.tick(now + 9min).empty());
    CHECK(e.tick(now + 10min).size() == 1);
}

TEST(alarm_snooze_for_chosen_length) {
    TimerEngine e(utc());
    auto now = t0();
    auto id = e.addAlarm(L"Wake", {.hour = 8, .minute = 1, .snooze = 9min});
    e.start(id, now);
    e.tick(now + 1min);
    e.snooze(id, now + 1min, 30min);
    CHECK(e.find(id)->snoozed);
    CHECK(e.tick(now + 30min).empty());
    CHECK(e.tick(now + 31min).size() == 1);
}

TEST(alarm_missed_while_asleep_is_not_rung) {
    TimerEngine e(utc());
    auto now = t0(); // 08:00
    auto once = e.addAlarm(L"once", {.hour = 9, .minute = 0});
    auto daily = e.addAlarm(L"daily", {.hour = 9, .minute = 0, .weekdays = 0x7f});
    e.start(once, now);
    e.start(daily, now);
    CHECK(e.nextAlarmFire() == sys_days{2026y / December / 17} + 9h);

    // Woke at 09:40: both were missed, and neither rings.
    auto ev = e.tick(now + 100min);
    CHECK(ev.size() == 2 && ev[0].type == TimerEvent::Type::AlarmMissed && ev[1].type == TimerEvent::Type::AlarmMissed);
    CHECK(e.find(once)->state == TimerState::Idle && !e.find(once)->nextFire);
    CHECK(e.find(daily)->state == TimerState::Running);
    CHECK(e.find(daily)->nextFire == sys_days{2026y / December / 18} + 9h);
    CHECK(e.nextAlarmFire() == sys_days{2026y / December / 18} + 9h);

    // Within the grace period it still rings.
    TimerEngine late(utc());
    auto id = late.addAlarm(L"late", {.hour = 9, .minute = 0});
    late.start(id, now);
    ev = late.tick(now + 70min);
    CHECK(ev.size() == 1 && ev[0].type == TimerEvent::Type::AlarmTriggered);
}

TEST(clock_change_reschedules_alarms_but_not_snoozes) {
    TimerEngine e(utc());
    auto now = t0(); // Thu 08:00
    auto daily = e.addAlarm(L"daily", {.hour = 9, .minute = 0, .weekdays = 0x7f});
    auto snoozy = e.addAlarm(L"snoozy", {.hour = 8, .minute = 0, .snooze = 10min});
    e.start(daily, now);
    e.start(snoozy, Instant{now.steady - 1min, now.wall - 1min});
    e.tick(now);
    e.snooze(snoozy, now); // 08:10

    // The clock is set back a day: the daily alarm is due on the "new" today.
    Instant back{now.steady + 1s, now.wall - 24h};
    CHECK(e.tick(back).empty());
    e.rescheduleAlarms(back);
    CHECK(e.find(daily)->nextFire == sys_days{2026y / December / 16} + 9h);
    CHECK(e.find(snoozy)->nextFire == sys_days{2026y / December / 17} + 8h + 10min);
}

TEST(time_zone_change_moves_alarms_to_new_local_time) {
    TimerEngine e(utc());
    auto now = t0(); // 08:00 UTC = 03:00 in New York
    auto id = e.addAlarm(L"nine", {.hour = 9, .minute = 0});
    e.start(id, now);
    CHECK(e.find(id)->nextFire == sys_days{2026y / December / 17} + 9h);
    e.setTimeZone(locate_zone("America/New_York"), now);
    CHECK(e.find(id)->nextFire == sys_days{2026y / December / 17} + 14h); // 09:00 EST
}

TEST(primary_prefers_ringing_then_shortest_countdown) {
    TimerEngine e(utc());
    auto now = t0();
    auto sw = e.addStopwatch(L"sw");
    auto a = e.addCountdown(L"long", 10min);
    auto b = e.addCountdown(L"short", 2min);
    CHECK(!e.primary(now).has_value());
    e.start(sw, now);
    CHECK(e.primary(now) == sw);
    e.start(a, now);
    e.start(b, now);
    CHECK(e.primary(now) == b);
    e.tick(now + 2min);
    CHECK(e.primary(now + 2min) == b); // ringing
    e.dismiss(b, now + 2min);
    CHECK(e.primary(now + 2min) == a);
}

TEST(add_time_extends_countdown) {
    TimerEngine e(utc());
    auto now = t0();
    auto id = e.addCountdown(L"Pasta", 10min);
    e.start(id, now);
    e.addTime(id, 1min, now + 4min); // 6 left -> 7 left, duration unchanged
    CHECK(e.displayValue(*e.find(id), now + 4min) == 7min);
    CHECK(e.find(id)->duration == 10min);

    e.addTime(id, 5min, now + 4min); // 7 left -> 12 left, duration grows to fit
    CHECK(e.displayValue(*e.find(id), now + 4min) == 12min);
    CHECK(e.find(id)->duration == 12min);

    e.tick(now + 16min);
    CHECK(e.find(id)->state == TimerState::Ringing);
    e.addTime(id, 1min, now + 17min); // ringing -> running again with 1 min left
    CHECK(e.find(id)->state == TimerState::Running);
    CHECK(e.displayValue(*e.find(id), now + 17min) == 1min);
}

TEST(update_alarm_rearms) {
    TimerEngine e(utc());
    auto now = t0(); // 08:00
    auto id = e.addAlarm(L"Call", {.hour = 9, .minute = 0});
    e.start(id, now);
    e.updateAlarm(id, {.hour = 8, .minute = 30}, now);
    CHECK(e.displayValue(*e.find(id), now) == 30min);
}

TEST(lap_while_paused_and_restore) {
    TimerEngine e(utc());
    auto now = t0();
    auto id = e.addStopwatch(L"sw");
    e.lap(id, now); // zero elapsed: ignored
    CHECK(e.find(id)->laps.empty());
    e.start(id, now);
    e.pause(id, now + 30s);
    e.lap(id, now + 40s);
    CHECK(e.find(id)->laps.size() == 1 && e.find(id)->laps[0] == 30s);

    RunClock c;
    c.restore(90s, true, now.steady);
    CHECK(c.elapsed(now.steady + 10s) == 100s);
}

TEST(format) {
    CHECK(format_duration(0ms) == L"00:00");
    CHECK(format_duration(1ms) == L"00:01"); // countdowns round up
    CHECK(format_duration(3723s) == L"1:02:03");
    CHECK(format_duration(83456ms, true) == L"01:23.4");
}

int main() {
    for (auto& c : registry()) {
        std::printf("%s\n", c.name);
        c.fn();
    }
    std::printf(g_failures ? "%d failure(s)\n" : "all passed\n", g_failures);
    return g_failures ? 1 : 0;
}
