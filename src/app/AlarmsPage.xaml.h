#pragma once

#include "AlarmsPage.g.h"

namespace winrt::Clepsy::implementation {

struct AlarmsPage : AlarmsPageT<AlarmsPage> {
    AlarmsPage() = default;
    using IInspectable = Windows::Foundation::IInspectable;
    using RoutedEventArgs = Microsoft::UI::Xaml::RoutedEventArgs;
    Clepsy::AppState State() const { return Clepsy::AppState::Current(); }

    void InitializeComponent();
    void AddAlarm_Click(IInspectable const&, RoutedEventArgs const&);
    void NotificationSettings_Click(IInspectable const&, RoutedEventArgs const&);
    void SoundBox_SelectionChanged(IInspectable const&, Microsoft::UI::Xaml::Controls::SelectionChangedEventArgs const&);
    void SnoozeBox_SelectionChanged(IInspectable const&, Microsoft::UI::Xaml::Controls::SelectionChangedEventArgs const&);
};

} // namespace winrt::Clepsy::implementation

namespace winrt::Clepsy::factory_implementation {
struct AlarmsPage : AlarmsPageT<AlarmsPage, implementation::AlarmsPage> {};
} // namespace winrt::Clepsy::factory_implementation
