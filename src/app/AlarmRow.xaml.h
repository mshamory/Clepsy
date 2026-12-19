#pragma once

#include "AlarmRow.g.h"

namespace winrt::Clepsy::implementation {

struct AlarmRow : AlarmRowT<AlarmRow> {
    AlarmRow() = default;

    Clepsy::AlarmVm Alarm() const { return GetValue(AlarmProperty()).try_as<Clepsy::AlarmVm>(); }
    void Alarm(Clepsy::AlarmVm const& v) { SetValue(AlarmProperty(), v); }
    static Microsoft::UI::Xaml::DependencyProperty AlarmProperty();

    void Edit_Click(Windows::Foundation::IInspectable const&, Microsoft::UI::Xaml::RoutedEventArgs const&);
    void Delete_Click(Windows::Foundation::IInspectable const&, Microsoft::UI::Xaml::RoutedEventArgs const&);
};

} // namespace winrt::Clepsy::implementation

namespace winrt::Clepsy::factory_implementation {
struct AlarmRow : AlarmRowT<AlarmRow, implementation::AlarmRow> {};
} // namespace winrt::Clepsy::factory_implementation
