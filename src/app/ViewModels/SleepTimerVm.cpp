#include "pch.h"
#include "SleepTimerVm.h"
#if __has_include("SleepTimerVm.g.cpp")
#include "SleepTimerVm.g.cpp"
#endif

#include "AppState.h"
#include "MediaSessionVm.h"
#include "Services/Fmt.h"

namespace winrt::Clepsy::implementation {

void SleepTimerVm::Choose(int minutes) {
    Set(selected_, minutes, L"SelectedMinutes");
    if (!IsRunning()) UpdateIdleText();
}

void SleepTimerVm::StartOrCancel() {
    if (IsRunning()) {
        Stop();
        clepsy::ui::State().Wake();
        return;
    }
    clepsy::Duration length;
    if (selected_ == TrackEnd) {
        auto focused = clepsy::ui::State().MediaImpl().Focused();
        auto remaining = focused ? get_self<MediaSessionVm>(focused)->Remaining() : std::nullopt;
        if (!remaining || *remaining <= clepsy::Duration{0}) {
            Set(display_, hstring{L"No track"}, L"DisplayText");
            return;
        }
        length = *remaining;
    } else {
        length = std::chrono::minutes{selected_};
    }
    endsAt_ = clepsy::SteadyClock::now() + length;
    RaiseRunning();
    Tick(clepsy::SteadyClock::now());
    clepsy::ui::State().Wake(); // schedule its end
}

void SleepTimerVm::Tick(clepsy::SteadyClock::time_point now) {
    if (!endsAt_) return;
    if (now >= *endsAt_) {
        Stop();
        clepsy::ui::State().PauseAllMedia();
        return;
    }
    Set(display_, hstring{clepsy::fmt::Countdown(std::chrono::duration_cast<clepsy::Duration>(*endsAt_ - now), false)},
        L"DisplayText");
}

void SleepTimerVm::Stop() {
    endsAt_.reset();
    RaiseRunning();
    UpdateIdleText();
}

void SleepTimerVm::UpdateIdleText() {
    Set(display_,
        hstring{selected_ == TrackEnd ? L"Track end" : clepsy::fmt::Countdown(std::chrono::minutes{selected_}, false)},
        L"DisplayText");
}

void SleepTimerVm::RaiseRunning() {
    Raise(L"IsRunning");
    Raise(L"ButtonText");
    Raise(L"Glyph");
}

} // namespace winrt::Clepsy::implementation
