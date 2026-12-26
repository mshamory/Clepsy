#pragma once

#include "core/Timer.h"

#include <winrt/Microsoft.UI.Dispatching.h>

#include <functional>
#include <memory>
#include <set>
#include <string>
#include <vector>

namespace clepsy {

// Windows notifications for timers and alarms that go off: toasts that stay on
// screen until answered, with Snooze and Dismiss buttons and, for timers, "+1 min".
// Alarms use the "alarm" scenario, which shows in Do not disturb too; timers are
// "reminders", which don't. Clepsy plays the sound itself, so they are silent.
// When Clepsy quits it leaves scheduled toasts behind for whatever is still due:
// Windows then plays the sound and handles Snooze and Dismiss by itself.
// Classic Windows toasts
// (the Windows App SDK's AppNotificationManager isn't supported self-contained):
// Clepsy registers its app ID in HKCU and receives clicks through a COM activator.
class Notifications {
public:
    enum class Action { Open, Snooze, Dismiss, AddMinute };

    struct Content {
        std::wstring title, body;
        int snoozeMinutes = 10; // preselected in the snooze-length picker
        bool alarm = true;      // an alarm, or a timer
    };
    // A toast for Windows to show at `at`, with a looping sound.
    struct Scheduled {
        TimerId id;
        WallTime at;
        Content content;
        std::wstring soundUri;
    };

    // `onAction` runs on the UI thread. `minutes` is the snooze length picked on the
    // notification (Snooze only).
    using Handler = std::function<void(TimerId, Action, int minutes)>;
    // Takes back what HandOver scheduled last time: Clepsy rings by itself again.
    Notifications(winrt::Microsoft::UI::Dispatching::DispatcherQueue ui, Handler onAction);
    ~Notifications();
    Notifications(Notifications const&) = delete;
    Notifications& operator=(Notifications const&) = delete;

    [[nodiscard]] bool available() const { return available_; }
    // One notification per ringing item; showing it again replaces it.
    void Show(TimerId id, Content const& content);
    void Remove(TimerId id);
    [[nodiscard]] bool Showing(TimerId id) const { return shown_.contains(id); }
    [[nodiscard]] std::set<TimerId> const& Shown() const { return shown_; }
    // Clepsy is quitting: removes its notifications (their buttons would act on
    // nothing) and schedules `upcoming` with Windows. Safe to call twice.
    void HandOver(std::vector<Scheduled> const& upcoming);

private:
    winrt::Microsoft::UI::Dispatching::DispatcherQueue ui_{nullptr};
    Handler onAction_;
    struct Impl;
    std::unique_ptr<Impl> impl_;
    bool available_ = false;
    std::set<TimerId> shown_;
};

} // namespace clepsy
