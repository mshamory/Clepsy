#include "pch.h"
#include "AppState.h"
#if __has_include("AppState.g.cpp")
#include "AppState.g.cpp"
#endif

#include "MediaSessionVm.h"
#include "Services/Fmt.h"
#include "Services/Scheduler.h"
#include "Services/MediaSession.h"
#include "Services/Notifications.h"
#include "Services/Sounds.h"
#include "Services/Storage.h"
#include "Services/TrayIcon.h"
#include "Shell.h"

using namespace std::chrono;
using namespace std::chrono_literals;
using namespace winrt::Windows::Foundation;

namespace clepsy::ui {
winrt::Clepsy::implementation::AppState& State() {
    return *winrt::get_self<winrt::Clepsy::implementation::AppState>(winrt::Clepsy::AppState::Current());
}
} // namespace clepsy::ui

namespace winrt::Clepsy::implementation {

namespace {

std::wstring Count(size_t n, std::wstring_view one, std::wstring_view many = {}) {
    if (n == 1) return std::format(L"1 {}", one);
    return many.empty() ? std::format(L"{} {}s", n, one) : std::format(L"{} {}", n, many);
}

std::wstring Join(std::initializer_list<std::wstring> parts) {
    std::wstring out;
    for (auto const& p : parts) {
        if (p.empty()) continue;
        if (!out.empty()) out += L"  \u00b7  ";
        out += p;
    }
    return out;
}

std::int64_t ToUnix(clepsy::WallTime t) { return t.time_since_epoch().count(); }
clepsy::WallTime FromUnix(std::int64_t s) { return clepsy::WallTime{seconds{s}}; }

} // namespace

AppState::AppState()
    : timers_(single_threaded_observable_vector<Clepsy::TimerVm>()),
      alarms_(single_threaded_observable_vector<Clepsy::AlarmVm>()),
      stopwatches_(single_threaded_observable_vector<Clepsy::StopwatchVm>()),
      running_(single_threaded_observable_vector<IInspectable>()), media_(make_self<MediaService>()),
      sleep_(make_self<SleepTimerVm>()), settings_(make_self<SettingsVm>()) {}

AppState::~AppState() = default;

Clepsy::AppState AppState::Current() {
    static Clepsy::AppState instance = make<AppState>();
    return instance;
}

// ── Startup ────────────────────────────────────────────────────────────────

void AppState::Initialize(Microsoft::UI::Dispatching::DispatcherQueue const& ui) {
    if (initialized_) return;
    Load();
    initialized_ = true;

    settings_->Changed = [this](std::wstring_view name) {
        dirty_ = true;
        if (name == L"Theme" && ThemeChanged) ThemeChanged();
        if (name == L"WakeForAlarms") Reschedule(clepsy::Instant::now());
        if (name == L"AlarmsInDoNotDisturb" || name == L"TimersInDoNotDisturb") OnDoNotDisturbChanged();
    };
    media_->PlayingChanged = [this](Clepsy::MediaSessionVm const& session) {
        Reschedule(clepsy::Instant::now()); // a playing session's position moves on screen
        if (session.IsPlaying()) ReleaseMediaKeys(); // the user turned to their music
        if (!settings_->StopwatchFollowsPlayback() || session != media_->Focused() || !selectedStopwatch_) return;
        auto* sw = get_self<StopwatchVm>(selectedStopwatch_);
        if (session.IsPlaying()) sw->Start();
        else {
            // The media key paused the player, and must resume it, not the stopwatch.
            if (smtcTarget_ == sw->Id()) smtcTarget_ = 0;
            sw->Pause();
        }
    };
    media_->PlayingAppeared = [this] { ReleaseMediaKeys(); };
    media_->InitializeAsync(ui);

    const auto now = clepsy::Instant::now();
    RefreshRunning();
    UpdateSummaries(now);
    RefreshAlert();

    // No polling: the scheduler wakes Tick() for the next deadline or visible change.
    scheduler_ = std::make_unique<clepsy::Scheduler>([this] { Tick(); },
                                                     [this](clepsy::Scheduler::Change c) { OnSystemChange(static_cast<int>(c)); });
    engine_.setTimeZone(clepsy::Scheduler::LocalZone(), now);
    Tick();
}

void AppState::AttachWindow(HWND hwnd) {
    hwnd_ = hwnd;
    auto ui = Microsoft::UI::Dispatching::DispatcherQueue::GetForCurrentThread();
    smtc_ = std::make_unique<clepsy::MediaSession>(hwnd, ui, [this](clepsy::MediaButton b) {
        OnMediaButton(static_cast<int>(b));
    });
    taskbar_.Attach(hwnd);
    tray_ = std::make_unique<clepsy::TrayIcon>();
    tray_->Activated = [this] {
        if (OpenRequested) OpenRequested();
    };
    tray_->Hovered = [this] { UpdateShell(clepsy::Instant::now()); };
    notifications_ = std::make_unique<clepsy::Notifications>(
        ui, [this](clepsy::TimerId id, clepsy::Notifications::Action a, int minutes) {
            OnNotificationAction(id, static_cast<int>(a), minutes);
        },
        [this] { OnDoNotDisturbChanged(); });
    tray_->BuildMenu = [this] {
        std::vector<clepsy::TrayIcon::MenuItem> items;
        items.push_back({L"Open Clepsy", [this] { if (OpenRequested) OpenRequested(); }, true});
        items.push_back({});
        auto timers = TrayTimerItems();
        if (timers.empty()) items.push_back({L"No timers running", nullptr});
        for (auto& [text, action] : timers) items.push_back({std::move(text), std::move(action)});
        items.push_back({});
        items.push_back({L"Quit Clepsy", [this] { if (QuitRequested) QuitRequested(); }});
        return items;
    };
    UpdateShell(clepsy::Instant::now());
}

void AppState::Load() {
    auto saved = clepsy::storage::Load();
    const auto now = clepsy::Instant::now();

    if (!saved) {
        // First run: a couple of examples so the design has something to show.
        CreateTimer(L"Tea", 4min, false);
        CreateTimer(L"Focus \u00b7 Pomodoro", 25min, false);
        auto alarm = CreateAlarm(L"Wake up", 7, 0, 0b0011111, std::wstring{clepsy::sounds::Default}, 10);
        alarm.Enabled(false);
        CreateStopwatch(L"Stopwatch 1");
        dirty_ = true;
        return;
    }

    auto& s = *saved;
    // How long Clepsy was closed; running countdowns and stopwatches kept going.
    const clepsy::Duration away = s.savedAt > 0 && ToUnix(now.wall) > s.savedAt
                                      ? duration_cast<clepsy::Duration>(seconds{ToUnix(now.wall) - s.savedAt})
                                      : clepsy::Duration{0};

    auto& st = s.settings;
    settings_->Theme(hstring{st.theme});
    settings_->PauseMediaOnTimerEnd(st.pauseMediaOnTimerEnd);
    settings_->PauseMediaDuringAlarm(st.pauseMediaDuringAlarm);
    settings_->StopwatchFollowsPlayback(st.stopwatchFollowsPlayback);
    settings_->DefaultSound(hstring{st.defaultSound});
    settings_->DefaultSnoozeMinutes(st.defaultSnoozeMinutes);
    settings_->CloseToTray(st.closeToTray);
    settings_->WakeForAlarms(st.wakeForAlarms);
    settings_->AlarmsInDoNotDisturb(st.alarmsInDoNotDisturb);
    settings_->TimersInDoNotDisturb(st.timersInDoNotDisturb);

    for (auto const& t : s.timers) {
        const auto id = engine_.addCountdown(t.name, clepsy::Duration{t.durationMs});
        clepsy::Timer* timer = engine_.find(id);
        if (t.stretchedMs) timer->stretched = clepsy::Duration{*t.stretchedMs};
        auto vm = make_self<TimerVm>(id);
        if (t.state == L"running" || t.state == L"paused") {
            const bool running = t.state == L"running";
            timer->clock.restore(clepsy::Duration{t.elapsedMs} + (running ? away : clepsy::Duration{0}), running,
                                 now.steady);
            timer->state = running ? clepsy::TimerState::Running : clepsy::TimerState::Paused;
            const clepsy::Duration over = timer->clock.elapsed(now.steady) - timer->runLength();
            if (running && over >= clepsy::Duration{0}) {
                // Finished while Clepsy was closed: show it as done, but don't ring late.
                timer->clock.restore(timer->runLength(), false, now.steady);
                timer->state = clepsy::TimerState::Ringing;
                quiet_.insert(id);
                vm->SetDoneAt(now.wall - duration_cast<seconds>(over));
            }
        } else if (t.state == L"done") {
            timer->clock.restore(timer->runLength(), false, now.steady);
            timer->state = clepsy::TimerState::Ringing;
            quiet_.insert(id);
            if (t.doneAt) vm->SetDoneAt(FromUnix(*t.doneAt));
        }
        vm->Refresh(now);
        timers_.Append(*vm);
    }

    for (auto const& a : s.alarms) {
        const auto id = engine_.addAlarm(a.label, {.hour = a.hour, .minute = a.minute,
                                                   .weekdays = AlarmVm::ToEngineDays(a.days),
                                                   .snooze = minutes{a.snoozeMinutes}});
        bool enabled = a.enabled;
        // A one-time alarm that came due while Clepsy was closed has passed.
        if (enabled && a.days == 0 && a.nextFire && *a.nextFire <= ToUnix(now.wall)) enabled = false;
        if (enabled) engine_.start(id, now);
        if (enabled && a.snoozed && a.nextFire && *a.nextFire > ToUnix(now.wall)) {
            clepsy::Timer* t = engine_.find(id); // still snoozed: ring when the snooze ends
            t->nextFire = FromUnix(*a.nextFire);
            t->snoozed = true;
        }
        alarms_.Append(make<AlarmVm>(id, a.sound));
    }

    for (auto const& w : s.stopwatches) {
        const auto id = engine_.addStopwatch(w.name);
        clepsy::Timer* sw = engine_.find(id);
        sw->clock.restore(clepsy::Duration{w.elapsedMs} + (w.running ? away : clepsy::Duration{0}), w.running,
                          now.steady);
        if (w.running) sw->state = clepsy::TimerState::Running;
        else if (w.elapsedMs > 0) sw->state = clepsy::TimerState::Paused;
        for (auto lap : w.lapsMs) sw->laps.push_back(clepsy::Duration{lap});
        auto vm = make_self<StopwatchVm>(id);
        if (w.firstStartedAt) vm->SetFirstStartedAt(FromUnix(*w.firstStartedAt));
        vm->RebuildLaps();
        vm->Refresh(now);
        stopwatches_.Append(*vm);
    }
    if (stopwatches_.Size() > 0) SelectedStopwatch(stopwatches_.GetAt(0));
}

void AppState::SaveNow() {
    clepsy::storage::StateDto s;
    const auto now = clepsy::Instant::now();
    s.savedAt = ToUnix(now.wall);
    for (auto const& vm : timers_) {
        auto* t = get_self<TimerVm>(vm);
        const clepsy::Timer* timer = engine_.find(t->Id());
        if (!timer) continue;
        clepsy::storage::TimerDto d;
        d.name = timer->label;
        d.durationMs = timer->duration.count();
        if (timer->stretched) d.stretchedMs = timer->stretched->count();
        d.elapsedMs = timer->clock.elapsed(now.steady).count();
        switch (timer->state) {
        case clepsy::TimerState::Running: d.state = L"running"; break;
        case clepsy::TimerState::Paused: d.state = L"paused"; break;
        case clepsy::TimerState::Ringing: d.state = L"done"; break;
        default: d.state = L"ready"; break;
        }
        if (t->DoneAt()) d.doneAt = ToUnix(*t->DoneAt());
        s.timers.push_back(std::move(d));
    }
    for (auto const& vm : alarms_) {
        auto* a = get_self<AlarmVm>(vm);
        const clepsy::Timer* timer = engine_.find(a->Id());
        if (!timer) continue;
        clepsy::storage::AlarmDto d;
        d.label = timer->label;
        d.hour = timer->alarm.hour;
        d.minute = timer->alarm.minute;
        d.days = a->Days();
        d.enabled = timer->state != clepsy::TimerState::Idle;
        d.sound = a->Sound();
        d.snoozeMinutes = static_cast<int>(timer->alarm.snooze.count());
        if (timer->nextFire) d.nextFire = ToUnix(*timer->nextFire);
        d.snoozed = timer->snoozed && timer->state == clepsy::TimerState::Running;
        s.alarms.push_back(std::move(d));
    }
    for (auto const& vm : stopwatches_) {
        auto* w = get_self<StopwatchVm>(vm);
        const clepsy::Timer* timer = engine_.find(w->Id());
        if (!timer) continue;
        clepsy::storage::StopwatchDto d;
        d.name = timer->label;
        d.elapsedMs = timer->clock.elapsed(now.steady).count();
        d.running = timer->state == clepsy::TimerState::Running;
        for (auto lap : timer->laps) d.lapsMs.push_back(lap.count());
        if (w->FirstStartedAt()) d.firstStartedAt = ToUnix(*w->FirstStartedAt());
        s.stopwatches.push_back(std::move(d));
    }
    s.settings = {std::wstring{settings_->Theme()},        settings_->PauseMediaOnTimerEnd(),
                  settings_->PauseMediaDuringAlarm(),     settings_->StopwatchFollowsPlayback(),
                  std::wstring{settings_->DefaultSound()}, settings_->DefaultSnoozeMinutes(),
                  settings_->CloseToTray(),                settings_->WakeForAlarms(),
                  settings_->AlarmsInDoNotDisturb(),       settings_->TimersInDoNotDisturb()};
    clepsy::storage::Save(s);
    dirty_ = false;
    lastSave_ = now.steady;
}

// ── Items ──────────────────────────────────────────────────────────────────

Clepsy::TimerVm AppState::CreateTimer(std::wstring const& name, clepsy::Duration duration, bool start) {
    const auto id = engine_.addCountdown(name, duration);
    auto vm = make_self<TimerVm>(id);
    timers_.Append(*vm);
    if (start) vm->Start();
    Raise(L"TimerCount");
    OnItemChanged();
    return *vm;
}

void AppState::DeleteTimer(Clepsy::TimerVm const& timer) {
    const auto id = get_self<TimerVm>(timer)->Id();
    uint32_t index;
    if (timers_.IndexOf(timer, index)) timers_.RemoveAt(index);
    engine_.remove(id);
    ClearAlertFor(id);
    Raise(L"TimerCount");
    OnItemChanged();
}

Clepsy::AlarmVm AppState::CreateAlarm(std::wstring const& label, int hour, int minute, int days,
                                      std::wstring const& sound, int snooze) {
    const auto id = engine_.addAlarm(label, {.hour = hour, .minute = minute,
                                             .weekdays = AlarmVm::ToEngineDays(days), .snooze = minutes{snooze}});
    engine_.start(id, clepsy::Instant::now());
    auto vm = make<AlarmVm>(id, sound);
    alarms_.Append(vm);
    Raise(L"AlarmCount");
    OnItemChanged();
    return vm;
}

void AppState::DeleteAlarm(Clepsy::AlarmVm const& alarm) {
    const auto id = get_self<AlarmVm>(alarm)->Id();
    if (get_self<AlarmVm>(alarm)->IsRinging()) DismissAlarm(id);
    uint32_t index;
    if (alarms_.IndexOf(alarm, index)) alarms_.RemoveAt(index);
    engine_.remove(id);
    ClearAlertFor(id);
    Raise(L"AlarmCount");
    OnItemChanged();
}

Clepsy::StopwatchVm AppState::CreateStopwatch(std::wstring const& name) {
    const auto id = engine_.addStopwatch(name);
    auto vm = make<StopwatchVm>(id);
    stopwatches_.Append(vm);
    SelectedStopwatch(vm);
    OnItemChanged();
    return vm;
}

void AppState::DeleteStopwatch(Clepsy::StopwatchVm const& stopwatch) {
    uint32_t index = 0;
    if (!stopwatches_.IndexOf(stopwatch, index)) return;
    stopwatches_.RemoveAt(index);
    engine_.remove(get_self<StopwatchVm>(stopwatch)->Id());
    if (selectedStopwatch_ == stopwatch) {
        const uint32_t n = stopwatches_.Size();
        SelectedStopwatch(n == 0 ? nullptr : stopwatches_.GetAt(std::min(index, n - 1)));
    }
    OnItemChanged();
}

void AppState::SelectedStopwatch(Clepsy::StopwatchVm const& value) {
    if (selectedStopwatch_ == value) return;
    selectedStopwatch_ = value;
    for (auto const& s : stopwatches_) get_self<StopwatchVm>(s)->SetSelected(s == value);
    Raise(L"SelectedStopwatch");
}

TimerVm* AppState::FindTimer(clepsy::TimerId id) const {
    for (auto const& t : timers_)
        if (get_self<TimerVm>(t)->Id() == id) return get_self<TimerVm>(t);
    return nullptr;
}

AlarmVm* AppState::FindAlarm(clepsy::TimerId id) const {
    for (auto const& a : alarms_)
        if (get_self<AlarmVm>(a)->Id() == id) return get_self<AlarmVm>(a);
    return nullptr;
}

// ── Ringing ────────────────────────────────────────────────────────────────

void AppState::OnTimerEvents(std::vector<clepsy::TimerEvent> const& events, clepsy::Instant now) {
    if (events.empty()) return;
    bool flash = false;
    for (auto const& ev : events) {
        if (ev.type == clepsy::TimerEvent::Type::AlarmMissed) {
            // Came due long ago (the PC slept through it): re-armed or turned off, not rung.
            if (auto* a = FindAlarm(ev.id)) a->Refresh(now);
            continue;
        }
        const clepsy::Timer* rung = engine_.find(ev.id);
        const bool aloud = rung && StyleFor(*rung).sound;
        flash |= aloud;
        if (ev.type == clepsy::TimerEvent::Type::CountdownFinished) {
            if (auto* t = FindTimer(ev.id)) t->MarkDone(now.wall);
            if (settings_->PauseMediaOnTimerEnd() && aloud) PauseAllMedia();
        } else if (settings_->PauseMediaDuringAlarm() && aloud) {
            PauseForAlarmAsync();
        }
        if (auto* a = FindAlarm(ev.id)) a->Refresh(now);
        if (auto* t = FindTimer(ev.id)) t->Refresh(now);
    }
    if (flash) FlashTaskbarButton();
    RefreshAlert();
    OnItemChanged();
}

void AppState::FlashTaskbarButton() {
    if (!hwnd_) return;
    FLASHWINFO fi{sizeof(fi), hwnd_, FLASHW_ALL | FLASHW_TIMERNOFG, 0, 0};
    FlashWindowEx(&fi);
    flashing_ = true;
}

// Windows itself only stops when the window comes to the front, but what rang may have
// been answered elsewhere: on the notification, with a media key, from the tray menu.
void AppState::StopFlashing() {
    if (!flashing_ || !hwnd_) return;
    FLASHWINFO fi{sizeof(fi), hwnd_, FLASHW_STOP, 0, 0};
    FlashWindowEx(&fi);
    flashing_ = false;
}

clepsy::BreakThrough AppState::AllowedInDoNotDisturb() const {
    return {.alarms = settings_->AlarmsInDoNotDisturb(), .timers = settings_->TimersInDoNotDisturb()};
}

clepsy::RingStyle AppState::StyleFor(clepsy::Timer const& t) const {
    const auto allowed = AllowedInDoNotDisturb();
    // Ask Windows only when the answer matters.
    const auto dnd = allowed.allows(t.kind) ? clepsy::DoNotDisturb::Unknown : clepsy::Notifications::ReadDoNotDisturb();
    return clepsy::ring_style(t.kind, allowed, dnd);
}

// Notes what Do Not Disturb keeps silent. An alarm or timer that no longer is (Do Not
// Disturb was turned off, or its setting on) now rings as if it had just gone off.
void AppState::UpdateHeld() {
    std::set<clepsy::TimerId> held;
    bool alarmReleased = false, timerReleased = false;
    for (auto const& t : engine_.timers()) {
        if (t.state != clepsy::TimerState::Ringing || quiet_.contains(t.id)) continue;
        if (!StyleFor(t).sound) held.insert(t.id);
        else if (held_.contains(t.id)) (t.kind == clepsy::TimerKind::Alarm ? alarmReleased : timerReleased) = true;
    }
    held_ = std::move(held);
    if (timerReleased && settings_->PauseMediaOnTimerEnd()) PauseAllMedia();
    if (alarmReleased && settings_->PauseMediaDuringAlarm()) PauseForAlarmAsync();
    if (alarmReleased || timerReleased) FlashTaskbarButton();
}

void AppState::OnDoNotDisturbChanged() {
    RefreshAlert();
    // The media keys, the taskbar and keeping the PC on depend on what is silent too.
    const auto now = clepsy::Instant::now();
    UpdateMediaSession(now, true);
    UpdateShell(now);
    Reschedule(now);
}

void AppState::RefreshAlert() {
    UpdateHeld();
    SyncNotifications();
    std::vector<clepsy::RingingItem> items;
    for (auto const& t : engine_.timers())
        if (t.state == clepsy::TimerState::Ringing && !quiet_.contains(t.id)) items.push_back({t.id, held_.contains(t.id)});
    const auto choice = clepsy::choose_ringing(items, alert_ ? alert_->source : 0);
    const clepsy::Timer* ringing = choice.shown ? engine_.find(*choice.shown) : nullptr;
    const clepsy::Timer* heard = choice.heard ? engine_.find(*choice.heard) : nullptr;
    sounding_ = heard != nullptr;
    if (heard) {
        const auto* a = FindAlarm(heard->id);
        // Alarms, which may be waking someone, start quietly; a finished timer is heard at once.
        clepsy::sounds::PlayLooping(a ? a->Sound() : std::wstring{settings_->DefaultSound()},
                                    heard->kind == clepsy::TimerKind::Alarm);
    } else {
        clepsy::sounds::Stop();
        StopFlashing();
    }

    if (!ringing) {
        if (alert_) {
            alert_.reset();
            Raise(L"HasAlert");
            Raise(L"AlertTitle");
            Raise(L"AlertMessage");
            Raise(L"AlertSnoozeText");
        }
        return;
    }

    Alert next{};
    next.source = ringing->id;
    if (ringing->kind == clepsy::TimerKind::Countdown) {
        next.title = hstring{ringing->label + L" is done"};
        next.message = hstring{L"Timer \u00b7 " + clepsy::fmt::Length(ringing->duration)};
        if (!heard) next.message = next.message + L" \u00b7 silent because Do Not Disturb is on";
    } else {
        const std::wstring label = ringing->label.empty() ? L"Alarm" : ringing->label;
        next.title = hstring{label + L" \u00b7 " + clepsy::fmt::ClockText(ringing->alarm.hour, ringing->alarm.minute)};
        next.message = heard ? L"Alarm" : L"Alarm \u00b7 silent because Do Not Disturb is on";
    }
    const bool changed =
        !alert_ || alert_->source != next.source || alert_->title != next.title || alert_->message != next.message;
    alert_ = next;
    if (changed) {
        Raise(L"HasAlert");
        Raise(L"AlertTitle");
        Raise(L"AlertMessage");
        Raise(L"AlertSnoozeText");
    }
}

void AppState::DismissAlert() {
    if (!alert_) return;
    const auto id = alert_->source;
    if (auto* t = FindTimer(id)) t->Reset();
    else DismissAlarm(id);
    RefreshAlert();
}

void AppState::DismissAlarm(clepsy::TimerId id) {
    engine_.dismiss(id, clepsy::Instant::now());
    if (auto* a = FindAlarm(id)) a->Refresh(clepsy::Instant::now());
    AfterAlarmSilenced();
}

void AppState::AfterAlarmSilenced() {
    const bool anyAlarmRinging = std::ranges::any_of(engine_.timers(), [](clepsy::Timer const& t) {
        return t.kind == clepsy::TimerKind::Alarm && t.state == clepsy::TimerState::Ringing;
    });
    if (!anyAlarmRinging) ResumeAfterAlarmAsync();
    RefreshAlert();
    OnItemChanged();
}

int AppState::SnoozeMinutesFor(clepsy::TimerId id) const {
    if (auto* a = FindAlarm(id)) return a->SnoozeMinutes();
    return settings_->DefaultSnoozeMinutes();
}

void AppState::Snooze(clepsy::TimerId id, int minutes) {
    const clepsy::Timer* t = engine_.find(id);
    if (!t || t->state != clepsy::TimerState::Ringing) return;
    if (minutes <= 0) minutes = SnoozeMinutesFor(id);
    if (auto* tv = FindTimer(id)) {
        tv->Snooze(minutes);
        RefreshAlert();
        return;
    }
    const auto now = clepsy::Instant::now();
    engine_.snooze(id, now, std::chrono::minutes{minutes});
    if (auto* a = FindAlarm(id)) a->Refresh(now);
    AfterAlarmSilenced();
}

void AppState::SnoozeAlert() {
    if (alert_) Snooze(alert_->source);
}

void AppState::OnNotificationAction(clepsy::TimerId id, int action, int minutes) {
    using Action = clepsy::Notifications::Action;
    const clepsy::Timer* t = id ? engine_.find(id) : nullptr;
    const bool ringing = t && t->state == clepsy::TimerState::Ringing;
    switch (static_cast<Action>(action)) {
    case Action::Snooze:
        if (ringing) Snooze(id, minutes);
        break;
    case Action::Dismiss:
        if (!ringing) break;
        if (auto* tv = FindTimer(id)) tv->Reset();
        else DismissAlarm(id);
        RefreshAlert();
        break;
    case Action::AddMinute:
        if (auto* tv = ringing ? FindTimer(id) : nullptr) {
            tv->AddMinute();
            RefreshAlert();
        }
        break;
    case Action::Open:
        if (OpenRequested) OpenRequested();
        break;
    }
    SyncNotifications();
}

namespace {

// What a notification says about a timer or alarm.
clepsy::Notifications::Content NotificationText(clepsy::Timer const& t, int snoozeMinutes) {
    if (t.kind == clepsy::TimerKind::Countdown)
        return {(t.label.empty() ? std::wstring{L"Timer"} : t.label) + L" is done",
                L"Timer \u00b7 " + clepsy::fmt::Length(t.duration), snoozeMinutes, false};
    return {(t.label.empty() ? std::wstring{L"Alarm"} : t.label) + L" \u00b7 " +
                clepsy::fmt::ClockText(t.alarm.hour, t.alarm.minute),
            L"Alarm", snoozeMinutes, true};
}

} // namespace

void AppState::HandOverToWindows() {
    if (!notifications_ || !notifications_->available()) return;
    // Two weeks of a repeating alarm; the count bounds how long quitting can take.
    constexpr auto kHorizon = days{14};
    constexpr size_t kMaxRings = 200;
    std::vector<clepsy::Notifications::Scheduled> upcoming;
    for (auto const& ring : engine_.upcomingRings(clepsy::Instant::now(), kHorizon, kMaxRings)) {
        const clepsy::Timer* t = engine_.find(ring.id);
        const auto* a = FindAlarm(ring.id);
        auto content = NotificationText(*t, SnoozeMinutesFor(ring.id));
        // Nobody can tell now whether Do Not Disturb will be on then.
        content.style = clepsy::ring_style(t->kind, AllowedInDoNotDisturb(), clepsy::DoNotDisturb::Unknown);
        upcoming.push_back({ring.id, ring.at, std::move(content),
                            clepsy::sounds::EventUri(a ? a->Sound() : std::wstring{settings_->DefaultSound()})});
    }
    notifications_->HandOver(upcoming);
}

// A notification for each timer or alarm that rings, gone once it no longer does,
// and shown anew when Do Not Disturb starts or stops holding it back.
// Timers found finished at startup (quiet) never rang, so they get none.
void AppState::SyncNotifications() {
    if (!notifications_ || !notifications_->available()) return;
    std::set<clepsy::TimerId> ringing;
    for (auto const& t : engine_.timers())
        if (t.state == clepsy::TimerState::Ringing && !quiet_.contains(t.id)) ringing.insert(t.id);
    const auto shown = notifications_->Shown();
    for (auto const& [id, style] : shown)
        if (!ringing.contains(id)) notifications_->Remove(id);
    for (auto id : ringing) {
        const clepsy::Timer* t = engine_.find(id);
        const auto style = StyleFor(*t);
        if (const auto it = shown.find(id); it != shown.end() && it->second.popup == style.popup) continue;
        auto content = NotificationText(*t, SnoozeMinutesFor(id));
        content.style = style;
        if (content.alarm && style.sound) {
            // What Clepsy is pausing for it (still "playing" while the pause is on its way).
            std::vector<std::wstring> apps;
            if (settings_->PauseMediaDuringAlarm())
                for (auto const& s : media_->Sessions()) {
                    const bool paused = std::ranges::find(pausedForAlarm_, s) != pausedForAlarm_.end();
                    const std::wstring app{s.AppName()};
                    if ((s.IsPlaying() || paused) && !app.empty() && std::ranges::find(apps, app) == apps.end())
                        apps.push_back(app);
                }
            if (!apps.empty()) {
                std::wstring names;
                for (size_t i = 0; i < apps.size(); ++i)
                    names += (i == 0 ? L"" : i + 1 == apps.size() ? L" and " : L", ") + apps[i];
                content.body += L"  \u00b7  " + names + L" paused, resumes when you dismiss";
            }
        }
        notifications_->Show(id, content);
    }
}

void AppState::ClearAlertFor(clepsy::TimerId id) {
    quiet_.erase(id);
    if (alert_) RefreshAlert(); // even if it shows another item: this one may be the one heard
}

void AppState::PauseAllMedia() {
    for (auto const& s : media_->Sessions())
        if (s.IsPlaying()) get_self<MediaSessionVm>(s)->PauseAsync();
}

fire_and_forget AppState::PauseForAlarmAsync() {
    auto strong = get_strong();
    std::vector<Clepsy::MediaSessionVm> playing;
    for (auto const& s : media_->Sessions())
        if (s.IsPlaying()) playing.push_back(s);
    for (auto const& s : playing)
        if (co_await get_self<MediaSessionVm>(s)->PauseAsync()) pausedForAlarm_.push_back(s);
}

fire_and_forget AppState::ResumeAfterAlarmAsync() {
    auto strong = get_strong();
    auto paused = std::move(pausedForAlarm_);
    pausedForAlarm_.clear();
    for (auto const& s : paused) {
        bool stillThere = false;
        for (auto const& live : media_->Sessions())
            if (live == s) stillThere = true;
        if (stillThere) co_await get_self<MediaSessionVm>(s)->PlayAsync();
    }
}

// ── Clock ──────────────────────────────────────────────────────────────────

void AppState::Tick() {
    const auto now = clepsy::Instant::now();
    OnTimerEvents(engine_.tick(now), now);

    for (auto const& t : timers_) get_self<TimerVm>(t)->Refresh(now);
    for (auto const& s : stopwatches_) get_self<StopwatchVm>(s)->Refresh(now);
    media_->Tick();
    sleep_->Tick(now.steady);

    const auto second = duration_cast<seconds>(now.steady.time_since_epoch()).count();
    if (second != lastSecond_) {
        lastSecond_ = second;
        for (auto const& a : alarms_) get_self<AlarmVm>(a)->Refresh(now);
        UpdateSummaries(now);
        UpdateMediaSession(now, false);
        UpdateShell(now);
    }
    if (dirty_ && now.steady - lastSave_ >= 2s) SaveNow();
    lastTickSteady_ = now.steady;
    lastTickWall_ = std::chrono::system_clock::now();
    Reschedule(now);
}

void AppState::Wake() {
    if (!initialized_ || !scheduler_) return;
    lastSecond_ = -1; // refresh the once-a-second texts too
    Tick();
}

bool AppState::Visible() const {
    return (hwnd_ && IsWindowVisible(hwnd_) && !IsIconic(hwnd_)) || clepsy::shell::OverlaysOpen();
}

// Arms the scheduler for the next moment anything happens or visibly changes.
// When nothing is running and no window is on screen, that is the next alarm
// (or a pending save), so an idle Clepsy doesn't wake the CPU at all.
void AppState::Reschedule(clepsy::Instant now) {
    if (!scheduler_) return;
    std::optional<clepsy::Duration> next;
    auto within = [&](clepsy::Duration d) {
        d = std::max(d, clepsy::Duration{1});
        if (!next || d < *next) next = d;
    };
    // Countdown digits change as whole seconds of time left pass; stopwatch digits as whole seconds elapsed.
    auto digitChange = [](clepsy::Duration value, bool countingDown) {
        const long long ms = value.count() % 1000;
        return clepsy::Duration{countingDown ? (ms == 0 ? 1000 : ms) : 1000 - ms} + 1ms;
    };

    // Deadlines: a countdown or alarm rings, the sleep timer ends, a save is due.
    if (auto d = engine_.timeUntilNextDeadline(now)) within(*d + 1ms);
    if (auto end = sleep_->EndsAt()) within(duration_cast<clepsy::Duration>(*end - now.steady) + 1ms);
    if (dirty_) within(duration_cast<clepsy::Duration>(lastSave_ + 2s - now.steady));

    if (Visible()) {
        within(1s); // clocks, "ended 2 min ago", time until alarms, the sleep timer
        for (auto const& t : engine_.timers()) {
            if (t.state != clepsy::TimerState::Running) continue;
            if (t.kind == clepsy::TimerKind::Stopwatch) within(40ms); // hundredths
            if (t.kind == clepsy::TimerKind::Countdown) {
                // The progress ring moves about 1/500 of the way round per step.
                within(std::clamp(duration_cast<clepsy::Duration>(t.runLength() / 500), clepsy::Duration{40},
                                  clepsy::Duration{1000}));
                within(digitChange(engine_.displayValue(t, now), true));
            }
        }
        for (auto const& s : media_->Sessions())
            if (s.IsPlaying() && get_self<MediaSessionVm>(s)->HasTimeline()) within(250ms);
    } else if (hwnd_ && IsIconic(hwnd_)) {
        // Minimised: only the taskbar button's progress bar moves. (Hidden, there is
        // no button; the media flyout moves its own bar and the tray tooltip is
        // refreshed when the pointer rests on the icon.)
        if (auto id = engine_.primary(now)) {
            const clepsy::Timer* t = engine_.find(*id);
            if (t && t->state == clepsy::TimerState::Running && t->kind == clepsy::TimerKind::Countdown)
                within(std::max(duration_cast<clepsy::Duration>(t->runLength() / 200), clepsy::Duration{1000}));
        }
    }

    scheduler_->WakeIn(next, next && *next >= 1s ? 50ms : 0ms);
    scheduler_->WakeAt(engine_.nextAlarmFire(), settings_->WakeForAlarms());
    // Not for what Do Not Disturb keeps silent: it may wait for hours.
    scheduler_->KeepAwake(sounding_);
}

void AppState::OnSystemChange(int change) {
    using Change = clepsy::Scheduler::Change;
    if (static_cast<Change>(change) == Change::SessionEnd) {
        SaveNow();
        HandOverToWindows();
        return;
    }
    const auto now = clepsy::Instant::now();
    const auto wallNow = std::chrono::system_clock::now();

    if (static_cast<Change>(change) == Change::Resume && lastTickWall_ != std::chrono::system_clock::time_point{}) {
        // Countdowns and stopwatches run on the steady clock, which counts time
        // asleep on current Windows. If it didn't, catch them up.
        const auto slept = duration_cast<clepsy::Duration>((wallNow - lastTickWall_) - (now.steady - lastTickSteady_));
        if (slept > 2s) {
            for (auto const& t : engine_.timers())
                if (t.state == clepsy::TimerState::Running && t.kind != clepsy::TimerKind::Alarm)
                    if (clepsy::Timer* m = engine_.find(t.id)) m->clock.restore(m->clock.elapsed(now.steady) + slept, true, now.steady);
            sleep_->Shift(-slept);
        }
    }

    // First ring (or mark as missed) whatever the jump or the sleep went past...
    OnTimerEvents(engine_.tick(now), now);
    // ...then move the remaining alarms to the new clock or time zone.
    if (static_cast<Change>(change) == Change::TimeZone) engine_.setTimeZone(clepsy::Scheduler::LocalZone(), now);
    else if (static_cast<Change>(change) == Change::Clock) engine_.rescheduleAlarms(now);

    for (auto const& a : alarms_) get_self<AlarmVm>(a)->Refresh(now);
    OnItemChanged();
    Wake();
}

void AppState::OnItemChanged() {
    if (!initialized_) return;
    dirty_ = true;
    const auto now = clepsy::Instant::now();
    RefreshRunning();
    UpdateSummaries(now);
    UpdateMediaSession(now, true);
    UpdateShell(now);
    SyncNotifications();
    Reschedule(now);
}

void AppState::RefreshRunning() {
    const auto now = clepsy::Instant::now();
    std::vector<std::pair<int, TimerVm*>> timers;
    for (auto const& t : timers_) {
        auto* vm = get_self<TimerVm>(t);
        switch (vm->State()) {
        case TimerStatus::Done: timers.push_back({0, vm}); break;
        case TimerStatus::Running: timers.push_back({1, vm}); break;
        case TimerStatus::Paused: timers.push_back({2, vm}); break;
        default: break;
        }
    }
    std::ranges::stable_sort(timers, [&](auto const& a, auto const& b) {
        if (a.first != b.first) return a.first < b.first;
        return a.second->Remaining(now) < b.second->Remaining(now);
    });
    std::vector<IInspectable> wanted;
    for (auto& [rank, vm] : timers) wanted.push_back(*vm);
    for (auto const& s : stopwatches_)
        if (s.IsRunning()) wanted.push_back(s);

    bool same = wanted.size() == running_.Size();
    for (uint32_t i = 0; same && i < wanted.size(); ++i) same = running_.GetAt(i) == wanted[i];
    if (!same) {
        running_.ReplaceAll(wanted);
        Raise(L"RunningCount");
    }
}

void AppState::UpdateSummaries(clepsy::Instant now) {
    const auto [hour, minute] = clepsy::fmt::LocalHourMinute(now.wall);
    Set(greeting_,
        hstring{hour < 5 ? L"Good evening" : hour < 12 ? L"Good morning" : hour < 18 ? L"Good afternoon" : L"Good evening"},
        L"Greeting");

    Clepsy::AlarmVm next{nullptr};
    std::optional<clepsy::WallTime> nextAt;
    for (auto const& a : alarms_) {
        auto at = get_self<AlarmVm>(a)->NextAt();
        if (at && (!nextAt || *at < *nextAt)) {
            nextAt = at;
            next = a;
        }
    }
    if (nextAlarm_ != next) {
        nextAlarm_ = next;
        Raise(L"NextAlarm");
    }
    std::wstring nextText;
    if (nextAt) {
        auto [h, m] = clepsy::fmt::LocalHourMinute(*nextAt);
        nextText = clepsy::fmt::ClockText(h, m);
    }
    nextAlarmText_ = nextText.empty() ? L"" : L"Next alarm " + nextText;

    size_t runningTimers = 0, doneTimers = 0;
    for (auto const& t : timers_) {
        runningTimers += t.IsRunning();
        doneTimers += t.IsDone();
    }
    Set(summary_,
        hstring{Join({clepsy::fmt::LongDate(),
                      runningTimers == 0 ? L"" : runningTimers == 1 ? L"1 timer running"
                                                                    : std::format(L"{} timers running", runningTimers),
                      nextText.empty() ? L"" : L"next alarm " + nextText})},
        L"Summary");

    Set(timersSummary_,
        hstring{Join({Count(timers_.Size(), L"timer"),
                      runningTimers ? std::format(L"{} running", runningTimers) : L"",
                      doneTimers ? std::format(L"{} needs attention", doneTimers) : L""})},
        L"TimersSummary");

    size_t on = 0;
    for (auto const& a : alarms_) on += a.Enabled();
    Set(alarmsSummary_,
        hstring{Join({Count(alarms_.Size(), L"alarm"), alarms_.Size() ? std::format(L"{} on", on) : L"",
                      next ? std::format(L"next: {} at {}", std::wstring{next.DisplayLabel()}, nextText) : L""})},
        L"AlarmsSummary");

    size_t runningStopwatches = 0;
    for (auto const& s : stopwatches_) runningStopwatches += s.IsRunning();
    Set(stopwatchesSummary_,
        hstring{Join({Count(stopwatches_.Size(), L"stopwatch", L"stopwatches"),
                      stopwatches_.Size() ? std::format(L"{} running", runningStopwatches) : L""})},
        L"StopwatchesSummary");
}

// ── System media controls (Clepsy's own timer in the media flyout) ────────

void AppState::UpdateMediaSession(clepsy::Instant now, bool /*force*/) {
    if (!smtc_ || !smtc_->available()) return;
    // Never an idle app, so play/pause stays with the user's music player.
    const auto target = engine_.mediaTimer(now, smtcTarget_, smtcHold_, held_);
    const clepsy::Timer* t = target ? engine_.find(*target) : nullptr;
    if (!t || t->id != smtcTarget_ || t->state != clepsy::TimerState::Paused) smtcHold_ = false;
    if (!t) {
        smtcTarget_ = 0;
        smtc_->clear();
        return;
    }
    smtcTarget_ = t->id;
    clepsy::MediaSession::Snapshot s;
    s.title = t->label.empty() ? L"Clepsy" : t->label;
    s.running = t->state == clepsy::TimerState::Running || t->state == clepsy::TimerState::Ringing;
    const clepsy::Duration v = engine_.displayValue(*t, now);
    switch (t->kind) {
    case clepsy::TimerKind::Countdown:
        // Text that doesn't change every second: the flyout's own progress bar counts down.
        if (t->state == clepsy::TimerState::Ringing) s.subtitle = L"Time's up";
        else if (t->state == clepsy::TimerState::Running) {
            const auto ends = now.wall + duration_cast<seconds>(v + 999ms);
            const auto [h, m] = clepsy::fmt::LocalHourMinute(ends);
            s.subtitle = L"Ends at " + clepsy::fmt::ClockText(h, m);
        } else s.subtitle = L"Paused \u00b7 " + clepsy::fmt::Countdown(v, false) + L" left";
        s.length = t->runLength();
        s.position = s.length - v;
        break;
    case clepsy::TimerKind::Stopwatch:
        s.subtitle = t->state == clepsy::TimerState::Running ? std::wstring{L"Stopwatch"}
                                                             : L"Paused \u00b7 " + clepsy::fmt::Stopwatch(v).first;
        s.position = v;
        s.length = duration_cast<clepsy::Duration>(ceil<hours>(v + 1s)); // a bar that fills each hour
        break;
    case clepsy::TimerKind::Alarm: s.subtitle = L"Ringing"; break;
    }
    smtc_->show(s);
}

void AppState::ReleaseMediaKeys() {
    const clepsy::Timer* t = smtcTarget_ ? engine_.find(smtcTarget_) : nullptr;
    if (!t || t->state != clepsy::TimerState::Paused) return;
    smtcTarget_ = 0;
    UpdateMediaSession(clepsy::Instant::now(), true);
}

void AppState::OnMediaButton(int button) {
    const auto b = static_cast<clepsy::MediaButton>(button);
    const clepsy::Timer* t = smtcTarget_ ? engine_.find(smtcTarget_) : nullptr;
    if (!t) return;
    const auto id = t->id;
    if (t->state == clepsy::TimerState::Ringing) {
        // Play/Pause on a ringing timer means "dismiss": the natural reaction
        // to an alarm going off while wearing headphones.
        if (auto* tv = FindTimer(id)) tv->Reset();
        else DismissAlarm(id);
        RefreshAlert();
        return;
    }
    smtcHold_ = b != clepsy::MediaButton::Stop && t->state == clepsy::TimerState::Running;
    if (auto* tv = FindTimer(id)) {
        if (b == clepsy::MediaButton::Stop) tv->Reset();
        else tv->Toggle();
        return;
    }
    for (auto const& s : stopwatches_) {
        auto* sw = get_self<StopwatchVm>(s);
        if (sw->Id() != id) continue;
        if (b == clepsy::MediaButton::Stop) sw->Reset();
        else sw->Toggle();
    }
}

// ── Taskbar button and notification area ─────────────────────────────────

namespace {

std::wstring MenuText(std::wstring text) {
    // '&' marks a mnemonic in menu text.
    for (size_t i = 0; (i = text.find(L'&', i)) != std::wstring::npos; i += 2) text.insert(i, 1, L'&');
    return text;
}

} // namespace

void AppState::Shutdown() {
    scheduler_.reset();
    clepsy::sounds::Stop();
    HandOverToWindows();
    notifications_.reset();
    tray_.reset();
    taskbar_.Show(clepsy::TaskbarProgress::State::None, 0);
}

void AppState::UpdateShell(clepsy::Instant now) {
    using Progress = clepsy::TaskbarProgress::State;
    const std::optional<clepsy::TimerId> target = engine_.primary(now, held_);
    const clepsy::Timer* t = target ? engine_.find(*target) : nullptr;

    // Taskbar button: the primary countdown's progress, red while anything rings.
    if (!t) taskbar_.Show(Progress::None, 0);
    else if (t->state == clepsy::TimerState::Ringing) taskbar_.Show(Progress::Error, 1);
    else if (t->kind == clepsy::TimerKind::Countdown && t->runLength().count() > 0) {
        const double left = static_cast<double>(engine_.displayValue(*t, now).count());
        taskbar_.Show(Progress::Normal, 1.0 - left / static_cast<double>(t->runLength().count()));
    } else taskbar_.Show(Progress::None, 0);

    if (!tray_) return;
    std::wstring tip = L"Clepsy";
    if (t) {
        const std::wstring name = t->label.empty() ? std::wstring{L"Timer"} : t->label;
        const clepsy::Duration v = engine_.displayValue(*t, now);
        if (t->state == clepsy::TimerState::Ringing)
            tip += L"\n" + name + (t->kind == clepsy::TimerKind::Countdown ? L" \u00b7 time's up" : L" \u00b7 ringing") +
                   (held_.contains(t->id) ? L" silently" : L"");
        else if (t->kind == clepsy::TimerKind::Countdown)
            tip += L"\n" + name + L" \u00b7 " + clepsy::fmt::Countdown(v, false) + L" left";
        else if (t->kind == clepsy::TimerKind::Stopwatch)
            tip += L"\n" + name + L" \u00b7 " + clepsy::fmt::Stopwatch(v).first;
    }
    if (!nextAlarmText_.empty()) tip += L"\n" + nextAlarmText_;
    tray_->SetTooltip(tip);
}

std::vector<std::pair<std::wstring, std::function<void()>>> AppState::TrayTimerItems() {
    const auto now = clepsy::Instant::now();
    std::vector<std::pair<std::wstring, std::function<void()>>> items;
    auto add = [&](clepsy::TimerId id, std::function<void()> toggle) {
        const clepsy::Timer* t = engine_.find(id);
        if (!t || items.size() >= 10) return;
        const std::wstring name = MenuText(t->label.empty() ? std::wstring{L"Timer"} : t->label);
        const clepsy::Duration v = engine_.displayValue(*t, now);
        const std::wstring time =
            t->kind == clepsy::TimerKind::Countdown ? clepsy::fmt::Countdown(v, false) : clepsy::fmt::Stopwatch(v).first;
        switch (t->state) {
        case clepsy::TimerState::Running: items.emplace_back(L"Pause " + name + L"\t" + time, std::move(toggle)); break;
        case clepsy::TimerState::Paused: items.emplace_back(L"Resume " + name + L"\t" + time, std::move(toggle)); break;
        case clepsy::TimerState::Ringing:
            items.emplace_back(L"Dismiss " + name, [this, id] {
                if (auto* tv = FindTimer(id)) tv->Reset();
                RefreshAlert();
            });
            break;
        default: break;
        }
    };
    for (auto const& a : alarms_) {
        const auto id = get_self<AlarmVm>(a)->Id();
        if (const auto* t = engine_.find(id); t && t->state == clepsy::TimerState::Ringing && items.size() < 10) {
            items.emplace_back(L"Dismiss " + MenuText(t->label.empty() ? std::wstring{L"Alarm"} : t->label), [this, id] {
                DismissAlarm(id);
                RefreshAlert();
            });
        }
    }
    for (auto const& tv : timers_) {
        auto* vm = get_self<TimerVm>(tv);
        add(vm->Id(), [vm = vm->get_strong()] { vm->Toggle(); });
    }
    for (auto const& sv : stopwatches_) {
        auto* vm = get_self<StopwatchVm>(sv);
        add(vm->Id(), [vm = vm->get_strong()] { vm->Toggle(); });
    }
    return items;
}

} // namespace winrt::Clepsy::implementation
