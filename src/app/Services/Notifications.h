#pragma once

#include "core/Timer.h"

#include <winrt/Microsoft.UI.Dispatching.h>

#include <functional>
#include <memory>
#include <set>
#include <string>

namespace clepsy {

// Windows notifications for timers and alarms that go off: an "alarm" toast
// that stays on screen until answered, with Snooze and Dismiss buttons.
// Clepsy plays the sound itself, so the toast is silent. Classic Windows toasts
// (the Windows App SDK's AppNotificationManager isn't supported self-contained):
// Clepsy registers its app ID in HKCU and receives clicks through a COM activator.
class Notifications {
public:
    enum class Action { Open, Snooze, Dismiss };

    // `onAction` runs on the UI thread. `minutes` is the snooze length picked on the
    // notification (Snooze only).
    using Handler = std::function<void(TimerId, Action, int minutes)>;
    Notifications(winrt::Microsoft::UI::Dispatching::DispatcherQueue ui, Handler onAction);
    // Removes Clepsy's notifications: after it quits they would act on nothing.
    ~Notifications();
    Notifications(Notifications const&) = delete;
    Notifications& operator=(Notifications const&) = delete;

    [[nodiscard]] bool available() const { return available_; }
    // One notification per ringing item; showing it again replaces it.
    void Show(TimerId id, std::wstring const& title, std::wstring const& body, int snoozeMinutes);
    void Remove(TimerId id);
    [[nodiscard]] bool Showing(TimerId id) const { return shown_.contains(id); }
    [[nodiscard]] std::set<TimerId> const& Shown() const { return shown_; }

private:
    winrt::Microsoft::UI::Dispatching::DispatcherQueue ui_{nullptr};
    Handler onAction_;
    struct Impl;
    std::unique_ptr<Impl> impl_;
    bool available_ = false;
    std::set<TimerId> shown_;
};

} // namespace clepsy
