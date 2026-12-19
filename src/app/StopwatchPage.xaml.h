#pragma once

#include "StopwatchPage.g.h"

namespace winrt::Clepsy::implementation {

struct StopwatchPage : StopwatchPageT<StopwatchPage> {
    StopwatchPage() = default;
    using IInspectable = Windows::Foundation::IInspectable;
    using RoutedEventArgs = Microsoft::UI::Xaml::RoutedEventArgs;
    Clepsy::AppState State() const { return Clepsy::AppState::Current(); }

    void InitializeComponent();
    void OnNavigatedTo(Microsoft::UI::Xaml::Navigation::NavigationEventArgs const&);
    void OnNavigatedFrom(Microsoft::UI::Xaml::Navigation::NavigationEventArgs const&);
    void List_SelectionChanged(IInspectable const&, Microsoft::UI::Xaml::Controls::SelectionChangedEventArgs const&);
    void AddStopwatch_Click(IInspectable const&, RoutedEventArgs const&);
    void Lap_Click(IInspectable const&, RoutedEventArgs const&);
    void Toggle_Click(IInspectable const&, RoutedEventArgs const&);
    void Reset_Click(IInspectable const&, RoutedEventArgs const&);
    void Rename_Click(IInspectable const& sender, RoutedEventArgs const&);
    void Delete_Click(IInspectable const& sender, RoutedEventArgs const&);

private:
    event_token stateChanged_{};
};

} // namespace winrt::Clepsy::implementation

namespace winrt::Clepsy::factory_implementation {
struct StopwatchPage : StopwatchPageT<StopwatchPage, implementation::StopwatchPage> {};
} // namespace winrt::Clepsy::factory_implementation
