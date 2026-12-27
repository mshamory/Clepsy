// Minimal self-contained test runner; swap for Catch2/GoogleTest once the
// suite grows (see docs/PLAN.md, milestone M1).
#include "app/Services/StateJson.h"
#include "core/Format.h"
#include "core/RingStyle.h"
#include "core/TimerEngine.h"
#include "core/Wave.h"

#include <cstdio>
#include <functional>
#include <vector>

#include <winrt/base.h>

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

    e.addTime(id, 5min, now + 4min); // 7 left -> 12 left, this run grows to fit
    CHECK(e.displayValue(*e.find(id), now + 4min) == 12min);
    CHECK(e.find(id)->runLength() == 12min);
    CHECK(e.find(id)->duration == 10min); // but the timer is still a 10-minute one

    e.tick(now + 16min);
    CHECK(e.find(id)->state == TimerState::Ringing);
    e.addTime(id, 1min, now + 17min); // ringing -> running again with 1 min left
    CHECK(e.find(id)->state == TimerState::Running);
    CHECK(e.displayValue(*e.find(id), now + 17min) == 1min);
}

TEST(snooze_and_add_time_keep_the_timers_own_length) {
    const auto now = t0();
    auto ringing = [&](TimerEngine& e) {
        auto id = e.addCountdown(L"Egg", 5s);
        e.start(id, now);
        CHECK(e.tick(now + 5s).size() == 1);
        return id;
    };
    auto snoozeWays = {std::function<void(TimerEngine&, TimerId)>{[&](auto& e, auto id) { e.addTime(id, 10min, now + 5s); }},
                       std::function<void(TimerEngine&, TimerId)>{[&](auto& e, auto id) { e.snooze(id, now + 5s, 10min); }}};
    for (auto const& snooze : snoozeWays) {
        // Snoozed for 10 minutes: this run lasts that long, and rings then.
        TimerEngine e(utc());
        auto id = ringing(e);
        snooze(e, id);
        CHECK(e.displayValue(*e.find(id), now + 5s) == 10min);
        CHECK(e.find(id)->duration == 5s && e.find(id)->runLength() == 10min);
        CHECK(e.tick(now + 10min).empty());
        CHECK(e.tick(now + 10min + 5s).size() == 1);

        // Dismissed or reset, and started again: 5 seconds.
        e.dismiss(id, now + 11min);
        CHECK(e.displayValue(*e.find(id), now + 11min) == 5s);
        e.start(id, now + 11min);
        CHECK(e.tick(now + 11min + 5s).size() == 1);
        snooze(e, id);
        e.reset(id);
        CHECK(e.displayValue(*e.find(id), now + 12min) == 5s && !e.find(id)->stretched);
    }

    // +1 min on a run that already has more than a minute behind it needs no stretching,
    // and a second snooze doesn't inherit the first one's length.
    TimerEngine e(utc());
    auto id = ringing(e);
    e.addTime(id, 30min, now + 5s);
    e.tick(now + 30min + 5s);
    e.addTime(id, 1min, now + 30min + 5s);
    CHECK(e.find(id)->runLength() == 1min && e.find(id)->duration == 5s);

    // +1 min while running, paused and before the start.
    for (int state = 0; state < 3; ++state) {
        TimerEngine e2(utc());
        auto t = e2.addCountdown(L"Egg", 5s);
        if (state > 0) e2.start(t, now);
        if (state > 1) e2.pause(t, now + 2s);
        e2.addTime(t, 1min, now + 2s);
        CHECK(e2.displayValue(*e2.find(t), now + 2s) == (state > 0 ? 63s : 65s));
        CHECK(e2.find(t)->duration == 5s);
        e2.reset(t);
        CHECK(e2.displayValue(*e2.find(t), now + 2s) == 5s);
    }
}

TEST(media_timer_keeps_only_the_paused_timer_it_showed) {
    TimerEngine e(utc());
    const auto now = t0();
    auto tea = e.addCountdown(L"Tea", 5min);
    auto cake = e.addCountdown(L"Cake", 40min);
    auto alarm = e.addAlarm(L"Alarm", {.hour = 9, .minute = 0});
    e.start(alarm, now);
    CHECK(!e.mediaTimer(now, 0, false)); // a waiting alarm doesn't take the media keys

    e.start(tea, now);
    CHECK(e.mediaTimer(now, 0, false) == tea);
    e.pause(tea, now + 1s);
    CHECK(e.mediaTimer(now + 1s, tea, false) == tea); // still there, so Play resumes it
    CHECK(!e.mediaTimer(now + 1s, 0, false));          // but not once it has been let go

    e.start(cake, now + 1s);
    CHECK(e.mediaTimer(now + 1s, tea, false) == cake); // paused in the window: on to what runs
    CHECK(e.mediaTimer(now + 1s, tea, true) == tea);   // paused with the key: the key resumes it

    e.tick(now + 1h); // everything rings
    CHECK(e.mediaTimer(now + 1h, tea, true) != tea);
    e.dismiss(cake, now + 1h);
    e.dismiss(alarm, now + 1h);
    e.reset(tea);
    CHECK(!e.mediaTimer(now + 1h, tea, true)); // reset: nothing left to resume
    e.remove(tea);
    CHECK(!e.mediaTimer(now + 1h, tea, true));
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

TEST(upcoming_rings_cover_countdowns_and_repeats) {
    TimerEngine e(utc());
    auto now = t0(); // Thu 08:00
    auto tea = e.addCountdown(L"Tea", 3min + 200ms);
    auto paused = e.addCountdown(L"paused", 5min);
    e.addCountdown(L"idle", 5min);
    auto sw = e.addStopwatch(L"sw");
    auto daily = e.addAlarm(L"daily", {.hour = 9, .minute = 0, .weekdays = 0x7f});
    auto once = e.addAlarm(L"once", {.hour = 10, .minute = 0});
    e.addAlarm(L"off", {.hour = 11, .minute = 0});
    for (auto id : {tea, paused, sw, daily, once}) e.start(id, now);
    e.pause(paused, now + 1s);

    auto rings = e.upcomingRings(now, 48h, 100);
    const auto day = sys_days{2026y / December / 17};
    CHECK(rings.size() == 4);
    CHECK(rings[0].id == tea && rings[0].at == now.wall + 181s); // never early
    CHECK(rings[1].id == daily && rings[1].at == day + 9h);
    CHECK(rings[2].id == once && rings[2].at == day + 10h);
    CHECK(rings[3].id == daily && rings[3].at == day + 24h + 9h);

    CHECK(e.upcomingRings(now, 48h, 2).size() == 2); // the soonest ones
    CHECK(e.upcomingRings(now, 1min, 100).empty());
}

TEST(upcoming_rings_with_snooze_and_ringing) {
    TimerEngine e(utc());
    auto now = t0(); // Thu 08:00
    auto daily = e.addAlarm(L"daily", {.hour = 8, .minute = 1, .weekdays = 0x7f});
    auto once = e.addAlarm(L"once", {.hour = 8, .minute = 1});
    e.start(daily, now);
    e.start(once, now);
    e.tick(now + 1min);
    const auto due = sys_days{2026y / December / 17} + 8h + 1min;

    // Both ringing: only the repeating one has another occurrence.
    auto rings = e.upcomingRings(now + 1min, 24h, 100);
    CHECK(rings.size() == 1 && rings[0].id == daily && rings[0].at == due + 24h);

    // Snoozed: the snooze first, then the normal schedule.
    e.snooze(daily, now + 1min, 10min);
    e.dismiss(once, now + 1min);
    rings = e.upcomingRings(now + 1min, 24h, 100);
    CHECK(rings.size() == 2 && rings[0].at == due + 10min && rings[1].at == due + 24h);
}

TEST(upcoming_rings_follow_dst) {
    TimerEngine e(locate_zone("America/New_York"));
    Instant now{SteadyClock::time_point{} + 1000h, sys_days{2027y / March / 13} + 13h}; // Sat 08:00 EST
    auto id = e.addAlarm(L"nine", {.hour = 9, .minute = 0, .weekdays = 0x7f});
    e.start(id, now);
    auto rings = e.upcomingRings(now, 47h, 100); // Monday's is exactly 48 h away
    CHECK(rings.size() == 2);
    CHECK(rings[0].at == sys_days{2027y / March / 13} + 14h); // 09:00 EST
    CHECK(rings[1].at == sys_days{2027y / March / 14} + 13h); // 09:00 EDT
}

namespace {

// A WAV file with an extra odd-sized chunk before the samples.
std::vector<std::uint8_t> wav(std::uint16_t format, std::uint16_t channels, std::uint32_t rate, std::uint16_t bits,
                              std::vector<std::int16_t> const& samples) {
    std::vector<std::uint8_t> f;
    auto put = [&](const void* p, std::size_t n) {
        const auto* b = static_cast<const std::uint8_t*>(p);
        f.insert(f.end(), b, b + n);
    };
    auto u16 = [&](std::uint16_t v) { put(&v, 2); };
    auto u32 = [&](std::uint32_t v) { put(&v, 4); };
    const auto bytes = static_cast<std::uint32_t>(samples.size() * 2);
    put("RIFF", 4);
    u32(4 + 24 + 12 + 8 + bytes);
    put("WAVE", 4);
    put("fmt ", 4);
    u32(16);
    u16(format);
    u16(channels);
    u32(rate);
    u32(rate * channels * bits / 8);
    u16(static_cast<std::uint16_t>(channels * bits / 8));
    u16(bits);
    put("LIST", 4);
    u32(3);
    put("abc", 4); // 3 bytes and a pad byte
    put("data", 4);
    u32(bytes);
    put(samples.data(), bytes);
    return f;
}

} // namespace

TEST(ring_style_in_do_not_disturb) {
    using enum DoNotDisturb;
    const RingStyle full{.sound = true, .popup = true, .insistent = true};
    const RingStyle polite{.sound = true, .popup = true, .insistent = false};
    const RingStyle held{.sound = false, .popup = false, .insistent = false};
    CHECK(!BreakThrough{}.alarms && !BreakThrough{}.timers); // both off by default
    // Every combination of the two switches: each kind follows its own only.
    for (bool alarms : {false, true})
        for (bool timers : {false, true})
            for (auto kind : {TimerKind::Alarm, TimerKind::Countdown}) {
                const BreakThrough allowed{.alarms = alarms, .timers = timers};
                const bool on = kind == TimerKind::Alarm ? alarms : timers;
                // On: Do Not Disturb makes no difference. Off: held back only when it is known to be on.
                CHECK(ring_style(kind, allowed, Off) == full);
                CHECK(ring_style(kind, allowed, On) == (on ? full : held));
                CHECK(ring_style(kind, allowed, Unknown) == (on ? full : polite));
            }
}

TEST(ringing_together_with_different_settings) {
    using Items = std::vector<RingingItem>;
    CHECK(choose_ringing(Items{}, 7) == RingChoice{});
    // Only silent ones: shown, not heard; the one shown so far stays.
    CHECK((choose_ringing(Items{{1, true}, {2, true}}, 0) == RingChoice{std::nullopt, 1}));
    CHECK((choose_ringing(Items{{1, true}, {2, true}}, 2) == RingChoice{std::nullopt, 2}));
    // One that may ring is heard and shown, whichever came first or was shown.
    for (TimerId current : {0u, 1u, 2u}) {
        CHECK((choose_ringing(Items{{1, true}, {2, false}}, current) == RingChoice{2, 2}));
        CHECK((choose_ringing(Items{{1, false}, {2, true}}, current) == RingChoice{1, 1}));
    }
    // Two that may ring: the one shown so far stays.
    CHECK((choose_ringing(Items{{1, false}, {2, false}, {3, true}}, 2) == RingChoice{2, 2}));
    // Dismissing the loud one leaves the silent one silent, and the other way round.
    CHECK((choose_ringing(Items{{1, true}}, 2) == RingChoice{std::nullopt, 1}));
    CHECK((choose_ringing(Items{{2, false}}, 1) == RingChoice{2, 2}));
}

TEST(silent_ones_leave_the_media_keys_alone) {
    TimerEngine e(utc());
    const auto now = t0();
    auto tea = e.addCountdown(L"Tea", 1min);
    auto cake = e.addCountdown(L"Cake", 40min);
    auto alarm = e.addAlarm(L"Alarm", {.hour = 8, .minute = 1});
    e.start(tea, now);
    e.start(alarm, now);
    const auto then = now + 1min;
    e.tick(then); // tea and the alarm ring
    CHECK(!e.mediaTimer(then, 0, false, {tea, alarm}));
    CHECK(e.mediaTimer(then, 0, false, {tea}) == alarm);
    CHECK(e.mediaTimer(then, 0, false, {alarm}) == tea);
    CHECK(e.primary(then, {tea}) == alarm); // elsewhere the loud one comes first
    CHECK(e.primary(then, {alarm}) == tea);
    e.dismiss(alarm, then);
    CHECK(e.primary(then, {tea}) == tea);
    e.start(cake, then);
    CHECK(e.mediaTimer(then, 0, false, {tea}) == cake);
    CHECK(e.primary(then, {tea}) == tea); // still needs an answer
}

TEST(saved_do_not_disturb_settings) {
    using namespace clepsy::storage;
    CHECK(!SettingsDto{}.alarmsInDoNotDisturb && !SettingsDto{}.timersInDoNotDisturb);
    for (bool alarms : {false, true})
        for (bool timers : {false, true}) {
            StateDto s;
            s.settings.alarmsInDoNotDisturb = alarms;
            s.settings.timersInDoNotDisturb = timers;
            const auto back = FromJson(ToJson(s));
            CHECK(back && back->settings.alarmsInDoNotDisturb == alarms && back->settings.timersInDoNotDisturb == timers);
        }
    // Saved before the timers' setting existed: off, and nothing else is lost.
    const auto old = FromJson(R"({"version":1,"savedAt":5,"timers":[{"name":"Tea","durationMs":240000,"state":"paused","elapsedMs":9}],)"
                              R"("settings":{"theme":"Dark","closeToTray":false,"alarmsInDoNotDisturb":true}})");
    CHECK(old && old->settings.alarmsInDoNotDisturb && !old->settings.timersInDoNotDisturb);
    CHECK(old && old->settings.theme == L"Dark" && !old->settings.closeToTray && old->savedAt == 5);
    CHECK(old && old->timers.size() == 1 && old->timers[0].durationMs == 240000 && old->timers[0].state == L"paused");
    CHECK(FromJson("\xEF\xBB\xBF{}") && !FromJson("{\"timers\":") && !FromJson(""));
}

TEST(parse_wave_reads_pcm16_only) {
    auto file = wav(1, 2, 22050, 16, {1, -2, 3, -4});
    auto w = parse_wave(file);
    CHECK(w && w->channels == 2 && w->sampleRate == 22050 && w->frames() == 2);
    CHECK(w && w->samples == std::vector<std::int16_t>({1, -2, 3, -4}));

    file.resize(file.size() - 3); // cut off: whole frames only
    w = parse_wave(file);
    CHECK(w && w->frames() == 1);

    CHECK(!parse_wave(wav(3, 2, 22050, 16, {1, 2}))); // float
    CHECK(!parse_wave(wav(1, 1, 22050, 8, {1, 2})));  // 8-bit
    CHECK(!parse_wave(wav(1, 0, 22050, 16, {1, 2}))); // no channels
    CHECK(!parse_wave(wav(1, 2, 22050, 16, {})));     // no samples
    CHECK(!parse_wave({}));
    file = wav(1, 2, 22050, 16, {1, 2});
    for (std::size_t n = 0; n <= 56; ++n) CHECK(!parse_wave(std::span{file}.first(n))); // cut in the headers
}

TEST(fade_in_rises_and_ends_on_a_whole_loop) {
    Wave w{.channels = 2, .sampleRate = 1000, .samples = std::vector<std::int16_t>(300 * 2, 10000)}; // 300 ms
    auto f = fade_in(w, 1000ms, 0.1);
    CHECK(f.size() == 1200 * 2); // four loops cover a second
    CHECK(f[0] == 1000 && f[1] == 1000);
    bool rising = true;
    for (std::size_t i = 2; i < f.size(); ++i) rising = rising && f[i] >= f[i - 2];
    CHECK(rising);
    CHECK(f[990 * 2] < 10000 && f[1000 * 2] == 10000 && f.back() == 10000);
    CHECK(fade_in(w, 0ms, 0.1).empty());
    CHECK(fade_in(Wave{}, 1s, 0.1).empty());
}

TEST(format) {
    CHECK(format_duration(0ms) == L"00:00");
    CHECK(format_duration(1ms) == L"00:01"); // countdowns round up
    CHECK(format_duration(3723s) == L"1:02:03");
    CHECK(format_duration(83456ms, true) == L"01:23.4");
}

int main() {
    winrt::init_apartment(); // for Windows' JSON parser
    for (auto& c : registry()) {
        std::printf("%s\n", c.name);
        c.fn();
    }
    std::printf(g_failures ? "%d failure(s)\n" : "all passed\n", g_failures);
    return g_failures ? 1 : 0;
}
