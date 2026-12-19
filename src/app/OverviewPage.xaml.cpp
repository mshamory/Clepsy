#include "pch.h"
#include "OverviewPage.xaml.h"
#if __has_include("OverviewPage.g.cpp")
#include "OverviewPage.g.cpp"
#endif

#include "Services/Dialogs.h"
#include "Services/Sounds.h"
#include "Shell.h"
#include "ViewModels/AppState.h"
#include "ViewModels/MediaSessionVm.h"

using namespace winrt;
using namespace winrt::Microsoft::UI::Xaml;
using namespace winrt::Microsoft::UI::Xaml::Controls;

namespace winrt::Clepsy::implementation {

void OverviewPage::Shuffle_Click(IInspectable const&, RoutedEventArgs const&) { clepsy::media_commands::Shuffle(); }
void OverviewPage::Previous_Click(IInspectable const&, RoutedEventArgs const&) { clepsy::media_commands::Previous(); }
void OverviewPage::PlayPause_Click(IInspectable const&, RoutedEventArgs const&) { clepsy::media_commands::PlayPause(); }
void OverviewPage::Next_Click(IInspectable const&, RoutedEventArgs const&) { clepsy::media_commands::Next(); }
void OverviewPage::Repeat_Click(IInspectable const&, RoutedEventArgs const&) { clepsy::media_commands::Repeat(); }
void OverviewPage::Position_ValueChanged(IInspectable const& sender, Primitives::RangeBaseValueChangedEventArgs const& e) {
    clepsy::media_commands::SeekIfUserMoved(sender.as<Slider>(), e.NewValue());
}

void OverviewPage::Overlay_Click(IInspectable const&, RoutedEventArgs const&) {
    // Prefer what's playing, then the timer that will finish first.
    if (auto session = State().Media().Focused()) return clepsy::shell::ShowOverlay(session);
    const auto now = clepsy::Instant::now();
    Clepsy::TimerVm best{nullptr};
    clepsy::Duration bestLeft{};
    for (auto const& t : State().Timers()) {
        if (!t.IsRunning()) continue;
        const auto left = get_self<TimerVm>(t)->Remaining(now);
        if (!best || left < bestLeft) {
            best = t;
            bestLeft = left;
        }
    }
    if (best) clepsy::shell::ShowOverlay(best);
}

void OverviewPage::NewTimer_Click(IInspectable const&, RoutedEventArgs const&) { clepsy::dialogs::AddTimer(); }
void OverviewPage::NewAlarm_Click(IInspectable const&, RoutedEventArgs const&) { clepsy::dialogs::AddAlarm(); }
void OverviewPage::NewStopwatch_Click(IInspectable const&, RoutedEventArgs const&) {
    clepsy::dialogs::AddStopwatch([] { clepsy::shell::Navigate(L"stopwatch"); });
}
void OverviewPage::ViewTimers_Click(IInspectable const&, RoutedEventArgs const&) { clepsy::shell::Navigate(L"timers"); }
void OverviewPage::NextAlarm_Tapped(IInspectable const&, Input::TappedRoutedEventArgs const&) {
    clepsy::shell::Navigate(L"alarms");
}

} // namespace winrt::Clepsy::implementation
