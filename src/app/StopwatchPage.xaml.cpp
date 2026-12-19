#include "pch.h"
#include "StopwatchPage.xaml.h"
#if __has_include("StopwatchPage.g.cpp")
#include "StopwatchPage.g.cpp"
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

void StopwatchPage::InitializeComponent() {
    StopwatchPageT<StopwatchPage>::InitializeComponent();
    List().SelectedItem(State().SelectedStopwatch());
}

// Search and "New stopwatch" can change the selection from outside the list.
void StopwatchPage::OnNavigatedTo(Navigation::NavigationEventArgs const&) {
    stateChanged_ = State().PropertyChanged([weak = get_weak()](auto&&, Data::PropertyChangedEventArgs const& e) {
        auto self = weak.get();
        if (!self || e.PropertyName() != L"SelectedStopwatch") return;
        auto selected = self->State().SelectedStopwatch();
        if (self->List().SelectedItem() != selected) self->List().SelectedItem(selected);
    });
}

void StopwatchPage::OnNavigatedFrom(Navigation::NavigationEventArgs const&) { State().PropertyChanged(stateChanged_); }

void StopwatchPage::List_SelectionChanged(IInspectable const&, SelectionChangedEventArgs const&) {
    if (auto stopwatch = List().SelectedItem().try_as<Clepsy::StopwatchVm>()) State().SelectedStopwatch(stopwatch);
}

void StopwatchPage::AddStopwatch_Click(IInspectable const&, RoutedEventArgs const&) { clepsy::dialogs::AddStopwatch(); }

void StopwatchPage::Lap_Click(IInspectable const&, RoutedEventArgs const&) {
    if (auto s = State().SelectedStopwatch()) s.Lap();
}
void StopwatchPage::Toggle_Click(IInspectable const&, RoutedEventArgs const&) {
    if (auto s = State().SelectedStopwatch()) s.Toggle();
}
void StopwatchPage::Reset_Click(IInspectable const&, RoutedEventArgs const&) {
    if (auto s = State().SelectedStopwatch()) s.Reset();
}

void StopwatchPage::Rename_Click(IInspectable const& sender, RoutedEventArgs const&) {
    if (auto s = sender.as<FrameworkElement>().Tag().try_as<Clepsy::StopwatchVm>()) clepsy::dialogs::RenameStopwatch(s);
}

void StopwatchPage::Delete_Click(IInspectable const& sender, RoutedEventArgs const&) {
    if (auto s = sender.as<FrameworkElement>().Tag().try_as<Clepsy::StopwatchVm>()) clepsy::ui::State().DeleteStopwatch(s);
}

} // namespace winrt::Clepsy::implementation
