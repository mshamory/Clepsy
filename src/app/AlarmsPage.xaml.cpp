#include "pch.h"
#include "AlarmsPage.xaml.h"
#if __has_include("AlarmsPage.g.cpp")
#include "AlarmsPage.g.cpp"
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

namespace {
constexpr int kSnoozeChoices[] = {5, 10, 15, 30};
}

void AlarmsPage::InitializeComponent() {
    AlarmsPageT<AlarmsPage>::InitializeComponent();
    auto settings = State().Settings();
    for (auto const& s : clepsy::sounds::All()) SoundBox().Items().Append(box_value(s.name));
    SoundBox().SelectedIndex(std::max(0, clepsy::sounds::IndexOf(settings.DefaultSound())));
    for (int m : kSnoozeChoices) SnoozeBox().Items().Append(box_value(std::format(L"{} minutes", m)));
    const auto at = std::ranges::find(kSnoozeChoices, settings.DefaultSnoozeMinutes()) - std::begin(kSnoozeChoices);
    SnoozeBox().SelectedIndex(at < 4 ? static_cast<int>(at) : 1);
}

void AlarmsPage::AddAlarm_Click(IInspectable const&, RoutedEventArgs const&) { clepsy::dialogs::AddAlarm(); }

void AlarmsPage::NotificationSettings_Click(IInspectable const&, RoutedEventArgs const&) {
    clepsy::shell::OpenUri(L"ms-settings:sound");
}

void AlarmsPage::SoundBox_SelectionChanged(IInspectable const&, SelectionChangedEventArgs const&) {
    if (const int i = SoundBox().SelectedIndex(); i >= 0) State().Settings().DefaultSound(clepsy::sounds::All()[i].key);
}

void AlarmsPage::SnoozeBox_SelectionChanged(IInspectable const&, SelectionChangedEventArgs const&) {
    if (const int i = SnoozeBox().SelectedIndex(); i >= 0) State().Settings().DefaultSnoozeMinutes(kSnoozeChoices[i]);
}

} // namespace winrt::Clepsy::implementation
