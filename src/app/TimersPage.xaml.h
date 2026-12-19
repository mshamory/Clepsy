#pragma once

#include "TimersPage.g.h"

namespace winrt::Clepsy::implementation {

struct TimersPage : TimersPageT<TimersPage> {
    TimersPage() = default;
    using IInspectable = Windows::Foundation::IInspectable;
    using RoutedEventArgs = Microsoft::UI::Xaml::RoutedEventArgs;
    Clepsy::AppState State() const { return Clepsy::AppState::Current(); }

    void AddTimer_Click(IInspectable const&, RoutedEventArgs const&);
    void Quick_Click(IInspectable const& sender, RoutedEventArgs const&);
};

} // namespace winrt::Clepsy::implementation

namespace winrt::Clepsy::factory_implementation {
struct TimersPage : TimersPageT<TimersPage, implementation::TimersPage> {};
} // namespace winrt::Clepsy::factory_implementation
