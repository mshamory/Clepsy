#pragma once

#include "TimerCard.g.h"

namespace winrt::Clepsy::implementation {

struct TimerCard : TimerCardT<TimerCard> {
    TimerCard() = default;

    Clepsy::TimerVm Timer() const { return GetValue(TimerProperty()).try_as<Clepsy::TimerVm>(); }
    void Timer(Clepsy::TimerVm const& v) { SetValue(TimerProperty(), v); }
    static Microsoft::UI::Xaml::DependencyProperty TimerProperty();

    void Toggle_Click(Windows::Foundation::IInspectable const&, Microsoft::UI::Xaml::RoutedEventArgs const&);
    void Reset_Click(Windows::Foundation::IInspectable const&, Microsoft::UI::Xaml::RoutedEventArgs const&);
    void AddMinute_Click(Windows::Foundation::IInspectable const&, Microsoft::UI::Xaml::RoutedEventArgs const&);
    void Overlay_Click(Windows::Foundation::IInspectable const&, Microsoft::UI::Xaml::RoutedEventArgs const&);
    void Edit_Click(Windows::Foundation::IInspectable const&, Microsoft::UI::Xaml::RoutedEventArgs const&);
    void Delete_Click(Windows::Foundation::IInspectable const&, Microsoft::UI::Xaml::RoutedEventArgs const&);
};

} // namespace winrt::Clepsy::implementation

namespace winrt::Clepsy::factory_implementation {
struct TimerCard : TimerCardT<TimerCard, implementation::TimerCard> {};
} // namespace winrt::Clepsy::factory_implementation
