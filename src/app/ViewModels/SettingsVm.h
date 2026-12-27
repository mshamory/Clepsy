#pragma once

#include "SettingsVm.g.h"
#include "Observable.h"

namespace winrt::Clepsy::implementation {

struct SettingsVm : SettingsVmT<SettingsVm>, clepsy::ui::Observable<SettingsVm> {
    SettingsVm() = default;

    hstring Theme() const { return theme_; }
    void Theme(hstring const& v) { Update(theme_, v, L"Theme"); }
    bool PauseMediaOnTimerEnd() const { return pauseOnTimerEnd_; }
    void PauseMediaOnTimerEnd(bool v) { Update(pauseOnTimerEnd_, v, L"PauseMediaOnTimerEnd"); }
    bool PauseMediaDuringAlarm() const { return pauseDuringAlarm_; }
    void PauseMediaDuringAlarm(bool v) { Update(pauseDuringAlarm_, v, L"PauseMediaDuringAlarm"); }
    bool StopwatchFollowsPlayback() const { return stopwatchFollows_; }
    void StopwatchFollowsPlayback(bool v) { Update(stopwatchFollows_, v, L"StopwatchFollowsPlayback"); }
    hstring DefaultSound() const { return defaultSound_; }
    void DefaultSound(hstring const& v) { Update(defaultSound_, v, L"DefaultSound"); }
    int32_t DefaultSnoozeMinutes() const { return defaultSnooze_; }
    void DefaultSnoozeMinutes(int32_t v) { Update(defaultSnooze_, v, L"DefaultSnoozeMinutes"); }
    // Closing the main window hides it; Clepsy keeps running in the notification area.
    bool CloseToTray() const { return closeToTray_; }
    void CloseToTray(bool v) { Update(closeToTray_, v, L"CloseToTray"); }
    bool WakeForAlarms() const { return wakeForAlarms_; }
    void WakeForAlarms(bool v) { Update(wakeForAlarms_, v, L"WakeForAlarms"); }

    // Alarms, and finished timers, sound and pop up even while Windows' Do Not Disturb is on.
    bool AlarmsInDoNotDisturb() const { return alarmsInDnd_; }
    void AlarmsInDoNotDisturb(bool v) { Update(alarmsInDnd_, v, L"AlarmsInDoNotDisturb"); }
    bool TimersInDoNotDisturb() const { return timersInDnd_; }
    void TimersInDoNotDisturb(bool v) { Update(timersInDnd_, v, L"TimersInDoNotDisturb"); }

    // Called with the property name after any change (persistence, theme).
    std::function<void(std::wstring_view)> Changed;

private:
    template <typename T, typename U>
    void Update(T& field, U const& value, std::wstring_view name) {
        if (Set(field, value, name) && Changed) Changed(name);
    }

    hstring theme_{L"System"};
    bool pauseOnTimerEnd_ = true;
    bool pauseDuringAlarm_ = true;
    bool stopwatchFollows_ = false;
    hstring defaultSound_{L"Alarm"};
    int32_t defaultSnooze_ = 10;
    bool closeToTray_ = true;
    bool wakeForAlarms_ = false;
    bool alarmsInDnd_ = false;
    bool timersInDnd_ = false;
};

} // namespace winrt::Clepsy::implementation
