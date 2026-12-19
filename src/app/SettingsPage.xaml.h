#pragma once

#include "SettingsPage.g.h"

namespace winrt::Clepsy::implementation {

struct SettingsPage : SettingsPageT<SettingsPage> {
    SettingsPage() = default;
    using IInspectable = Windows::Foundation::IInspectable;
    using RoutedEventArgs = Microsoft::UI::Xaml::RoutedEventArgs;
    Clepsy::AppState State() const { return Clepsy::AppState::Current(); }

    void InitializeComponent();
    void ThemeBox_SelectionChanged(IInspectable const&, Microsoft::UI::Xaml::Controls::SelectionChangedEventArgs const&);
    void NotificationSettings_Click(IInspectable const&, RoutedEventArgs const&);
};

} // namespace winrt::Clepsy::implementation

namespace winrt::Clepsy::factory_implementation {
struct SettingsPage : SettingsPageT<SettingsPage, implementation::SettingsPage> {};
} // namespace winrt::Clepsy::factory_implementation
