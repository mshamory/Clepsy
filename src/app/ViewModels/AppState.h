#pragma once

#include "AppState.g.h"
#include "Observable.h"
#include "core/RingStyle.h"
#include "core/TimerEngine.h"
#include "Services/Taskbar.h"

#include "AlarmVm.h"
#include "MediaService.h"
#include "SettingsVm.h"
#include "SleepTimerVm.h"
#include "StopwatchVm.h"
#include "TimerVm.h"

#include <memory>
#include <set>

namespace clepsy {
class MediaSession;
class Notifications;
class Scheduler;
class TrayIcon;
}

namespace winrt::Clepsy::implementation {

// All of Clepsy's state: the timer engine and the view models over it, media
// sessions and settings, plus the clock that drives them.
struct AppState : AppStateT<AppState>, clepsy::ui::Observable<AppState> {
    AppState();
    ~AppState();

    static Clepsy::AppState Current();

    Windows::Foundation::Collections::IObservableVector<Clepsy::TimerVm> Timers() const { return timers_; }
    Windows::Foundation::Collections::IObservableVector<Clepsy::AlarmVm> Alarms() const { return alarms_; }
    Windows::Foundation::Collections::IObservableVector<Clepsy::StopwatchVm> Stopwatches() const { return stopwatches_; }
    Windows::Foundation::Collections::IObservableVector<Windows::Foundation::IInspectable> Running() const { return running_; }
    Clepsy::MediaService Media() const { return *media_; }
    Clepsy::SleepTimerVm SleepTimer() const { return *sleep_; }
    Clepsy::SettingsVm Settings() const { return *settings_; }

    Clepsy::AlarmVm NextAlarm() const { return nextAlarm_; }
    Clepsy::StopwatchVm SelectedStopwatch() const { return selectedStopwatch_; }
    void SelectedStopwatch(Clepsy::StopwatchVm const& value);
    hstring Greeting() const { return greeting_; }
    hstring Summary() const { return summary_; }
    hstring TimersSummary() const { return timersSummary_; }
    hstring AlarmsSummary() const { return alarmsSummary_; }
    hstring StopwatchesSummary() const { return stopwatchesSummary_; }
    int32_t RunningCount() const { return static_cast<int32_t>(running_.Size()); }
    int32_t TimerCount() const { return static_cast<int32_t>(timers_.Size()); }
    int32_t AlarmCount() const { return static_cast<int32_t>(alarms_.Size()); }
    bool HasAlert() const { return alert_.has_value(); }
    hstring AlertTitle() const { return alert_ ? alert_->title : hstring{}; }
    hstring AlertMessage() const { return alert_ ? alert_->message : hstring{}; }
    hstring AlertSnoozeText() const {
        return alert_ ? hstring{std::format(L"Snooze {} min", SnoozeMinutesFor(alert_->source))} : hstring{};
    }

    // ── App-side API ───────────────────────────────────────────────────
    void Initialize(Microsoft::UI::Dispatching::DispatcherQueue const& ui);
    void AttachWindow(HWND hwnd);
    clepsy::TimerEngine& Engine() { return engine_; }
    MediaService& MediaImpl() { return *media_; }
    SleepTimerVm& SleepImpl() { return *sleep_; }
    SettingsVm& SettingsImpl() { return *settings_; }

    Clepsy::TimerVm CreateTimer(std::wstring const& name, clepsy::Duration duration, bool start);
    void DeleteTimer(Clepsy::TimerVm const& timer);
    Clepsy::AlarmVm CreateAlarm(std::wstring const& label, int hour, int minute, int days, std::wstring const& sound,
                                int snooze);
    void DeleteAlarm(Clepsy::AlarmVm const& alarm);
    Clepsy::StopwatchVm CreateStopwatch(std::wstring const& name);
    void DeleteStopwatch(Clepsy::StopwatchVm const& stopwatch);

    void DismissAlert();
    void SnoozeAlert();
    // Ring again after the alarm's snooze length (a timer: the default snooze length).
    void Snooze(clepsy::TimerId id, int minutes = 0); // 0: the default length
    void DismissAlarm(clepsy::TimerId id);
    void ClearAlertFor(clepsy::TimerId id);
    void PauseAllMedia();

    // Called by the view models whenever something worth saving or summarizing changes.
    void OnItemChanged();
    void SaveNow();
    // Removes the notification-area icon and taskbar progress when Clepsy exits.
    void Shutdown();
    // Something visible may have changed (a window was shown, minimised or hidden, an
    // overlay opened or closed, a sleep timer started): update now and reschedule.
    void Wake();

    std::function<void()> ThemeChanged;
    // From the notification-area icon: show the main window, or quit for real.
    std::function<void()> OpenRequested;
    std::function<void()> QuitRequested;

private:
    struct Alert {
        hstring title;
        hstring message;
        clepsy::TimerId source;
    };

    void Load();
    void Tick();
    void OnTimerEvents(std::vector<clepsy::TimerEvent> const& events, clepsy::Instant now);
    void RefreshAlert();
    // The settings or Windows changed what Do Not Disturb holds back.
    void OnDoNotDisturbChanged();
    clepsy::BreakThrough AllowedInDoNotDisturb() const;
    // How an item should ring now, given the settings and Do Not Disturb.
    clepsy::RingStyle StyleFor(clepsy::Timer const& t) const;
    void UpdateHeld();
    void FlashTaskbarButton();
    void StopFlashing();
    // Stops showing a paused timer as Clepsy's media session.
    void ReleaseMediaKeys();
    void RefreshRunning();
    void UpdateSummaries(clepsy::Instant now);
    void UpdateMediaSession(clepsy::Instant now, bool force);
    void UpdateShell(clepsy::Instant now);
    void SyncNotifications();
    // Clepsy is about to end: Windows rings what is still due (Notifications::HandOver).
    void HandOverToWindows();
    void OnNotificationAction(clepsy::TimerId id, int action, int minutes);
    void AfterAlarmSilenced();
    int SnoozeMinutesFor(clepsy::TimerId id) const;
    void Reschedule(clepsy::Instant now);
    void OnSystemChange(int change);
    bool Visible() const;
    std::vector<std::pair<std::wstring, std::function<void()>>> TrayTimerItems();
    void OnMediaButton(int button);
    fire_and_forget PauseForAlarmAsync();
    fire_and_forget ResumeAfterAlarmAsync();
    TimerVm* FindTimer(clepsy::TimerId id) const;
    AlarmVm* FindAlarm(clepsy::TimerId id) const;

    clepsy::TimerEngine engine_;
    Windows::Foundation::Collections::IObservableVector<Clepsy::TimerVm> timers_;
    Windows::Foundation::Collections::IObservableVector<Clepsy::AlarmVm> alarms_;
    Windows::Foundation::Collections::IObservableVector<Clepsy::StopwatchVm> stopwatches_;
    Windows::Foundation::Collections::IObservableVector<Windows::Foundation::IInspectable> running_;
    com_ptr<MediaService> media_;
    com_ptr<SleepTimerVm> sleep_;
    com_ptr<SettingsVm> settings_;

    Clepsy::AlarmVm nextAlarm_{nullptr};
    Clepsy::StopwatchVm selectedStopwatch_{nullptr};
    hstring greeting_, summary_, timersSummary_, alarmsSummary_, stopwatchesSummary_;
    std::optional<Alert> alert_;

    std::unique_ptr<clepsy::Scheduler> scheduler_;
    HWND hwnd_ = nullptr;
    std::unique_ptr<clepsy::MediaSession> smtc_;
    std::unique_ptr<clepsy::TrayIcon> tray_;
    std::unique_ptr<clepsy::Notifications> notifications_;
    clepsy::TaskbarProgress taskbar_;
    std::wstring nextAlarmText_;
    clepsy::TimerId smtcTarget_ = 0;
    bool smtcHold_ = false; // smtcTarget_ was paused with a media key, so the next press resumes it
    bool flashing_ = false; // the taskbar button was asked to flash
    long long lastSecond_ = -1;
    std::vector<Clepsy::MediaSessionVm> pausedForAlarm_;
    std::set<clepsy::TimerId> quiet_; // finished while Clepsy was closed: shown as done, never rung
    std::set<clepsy::TimerId> held_;  // ringing silently because of Do Not Disturb
    bool sounding_ = false;           // a sound is playing
    bool initialized_ = false;
    bool dirty_ = false;
    clepsy::SteadyClock::time_point lastSave_{};
    // Both clocks at the last tick, to notice a steady clock that stood still during sleep.
    clepsy::SteadyClock::time_point lastTickSteady_{};
    std::chrono::system_clock::time_point lastTickWall_{};
};

} // namespace winrt::Clepsy::implementation

namespace winrt::Clepsy::factory_implementation {
struct AppState : AppStateT<AppState, implementation::AppState> {};
} // namespace winrt::Clepsy::factory_implementation

namespace clepsy::ui {
// The single AppState, as its implementation type.
winrt::Clepsy::implementation::AppState& State();
} // namespace clepsy::ui
