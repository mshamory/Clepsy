#pragma once

#include "OverviewPage.g.h"

namespace winrt::Clepsy::implementation {

struct OverviewPage : OverviewPageT<OverviewPage> {
    OverviewPage() = default;
    using IInspectable = Windows::Foundation::IInspectable;
    using RoutedEventArgs = Microsoft::UI::Xaml::RoutedEventArgs;
    Clepsy::AppState State() const { return Clepsy::AppState::Current(); }

    void Shuffle_Click(IInspectable const&, RoutedEventArgs const&);
    void Previous_Click(IInspectable const&, RoutedEventArgs const&);
    void PlayPause_Click(IInspectable const&, RoutedEventArgs const&);
    void Next_Click(IInspectable const&, RoutedEventArgs const&);
    void Repeat_Click(IInspectable const&, RoutedEventArgs const&);
    void Position_ValueChanged(IInspectable const& sender, Microsoft::UI::Xaml::Controls::Primitives::RangeBaseValueChangedEventArgs const& e);
    void Overlay_Click(IInspectable const&, RoutedEventArgs const&);
    void NewTimer_Click(IInspectable const&, RoutedEventArgs const&);
    void NewAlarm_Click(IInspectable const&, RoutedEventArgs const&);
    void NewStopwatch_Click(IInspectable const&, RoutedEventArgs const&);
    void ViewTimers_Click(IInspectable const&, RoutedEventArgs const&);
    void NextAlarm_Tapped(IInspectable const&, Microsoft::UI::Xaml::Input::TappedRoutedEventArgs const&);
};

} // namespace winrt::Clepsy::implementation

namespace winrt::Clepsy::factory_implementation {
struct OverviewPage : OverviewPageT<OverviewPage, implementation::OverviewPage> {};
} // namespace winrt::Clepsy::factory_implementation
