#pragma once

#include "SleepTimerVm.g.h"
#include "Observable.h"
#include "core/Instant.h"

namespace winrt::Clepsy::implementation {

// Pauses every media session after a while, or when the current track ends.
// Runs while Clepsy is open.
struct SleepTimerVm : SleepTimerVmT<SleepTimerVm>, clepsy::ui::Observable<SleepTimerVm> {
    static constexpr int TrackEnd = 0; // SelectedMinutes value meaning "when the track ends"

    SleepTimerVm() = default;

    int32_t SelectedMinutes() const { return selected_; }
    bool IsRunning() const { return endsAt_.has_value(); }
    hstring DisplayText() const { return display_; }
    hstring ButtonText() const { return IsRunning() ? L"Cancel" : L"Start"; }
    hstring Glyph() const { return IsRunning() ? L"Reset" : L"Play"; }

    // App-side API.
    void Choose(int minutes);
    void StartOrCancel();
    void Tick(clepsy::SteadyClock::time_point now);
    std::optional<clepsy::SteadyClock::time_point> EndsAt() const { return endsAt_; }
    // Move the end time (when the steady clock missed time asleep).
    void Shift(clepsy::Duration delta) {
        if (endsAt_) *endsAt_ += delta;
    }

private:
    void Stop();
    void UpdateIdleText();
    void RaiseRunning();

    int selected_ = 30;
    std::optional<clepsy::SteadyClock::time_point> endsAt_;
    hstring display_{L"30:00"};
};

} // namespace winrt::Clepsy::implementation
