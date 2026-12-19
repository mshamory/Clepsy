#pragma once

#include "NowPlayingPage.g.h"

namespace winrt::Clepsy::implementation {

struct NowPlayingPage : NowPlayingPageT<NowPlayingPage> {
    NowPlayingPage() = default;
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
    void Session_Tapped(IInspectable const& sender, Microsoft::UI::Xaml::Input::TappedRoutedEventArgs const&);
    void SessionPlay_Click(IInspectable const& sender, RoutedEventArgs const&);
    void SleepPreset_Click(IInspectable const& sender, RoutedEventArgs const&);
    void SleepStart_Click(IInspectable const&, RoutedEventArgs const&);
};

} // namespace winrt::Clepsy::implementation

namespace winrt::Clepsy::factory_implementation {
struct NowPlayingPage : NowPlayingPageT<NowPlayingPage, implementation::NowPlayingPage> {};
} // namespace winrt::Clepsy::factory_implementation
