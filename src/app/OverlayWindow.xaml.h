#pragma once

#include "OverlayWindow.g.h"

namespace winrt::Clepsy::implementation {

struct OverlayWindow : OverlayWindowT<OverlayWindow> {
    OverlayWindow() = default;
    OverlayWindow(Clepsy::TimerVm const& timer, Clepsy::MediaSessionVm const& session)
        : timer_(timer), session_(session) {}
    void InitializeComponent();

    Clepsy::TimerVm Timer() const { return timer_; }
    Clepsy::MediaSessionVm Session() const { return session_; }
    hstring Caption() const;

    void TimerToggle_Click(Windows::Foundation::IInspectable const&, Microsoft::UI::Xaml::RoutedEventArgs const&);
    void TimerReset_Click(Windows::Foundation::IInspectable const&, Microsoft::UI::Xaml::RoutedEventArgs const&);
    void TimerAddMinute_Click(Windows::Foundation::IInspectable const&, Microsoft::UI::Xaml::RoutedEventArgs const&);
    void MediaPlayPause_Click(Windows::Foundation::IInspectable const&, Microsoft::UI::Xaml::RoutedEventArgs const&);
    void MediaPrevious_Click(Windows::Foundation::IInspectable const&, Microsoft::UI::Xaml::RoutedEventArgs const&);
    void MediaNext_Click(Windows::Foundation::IInspectable const&, Microsoft::UI::Xaml::RoutedEventArgs const&);
    void OpenMain_Click(Windows::Foundation::IInspectable const&, Microsoft::UI::Xaml::RoutedEventArgs const&);

private:
    Clepsy::TimerVm timer_{nullptr};
    Clepsy::MediaSessionVm session_{nullptr};
};

} // namespace winrt::Clepsy::implementation

namespace winrt::Clepsy::factory_implementation {
struct OverlayWindow : OverlayWindowT<OverlayWindow, implementation::OverlayWindow> {};
} // namespace winrt::Clepsy::factory_implementation
