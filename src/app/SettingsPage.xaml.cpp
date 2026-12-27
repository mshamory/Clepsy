#include "pch.h"
#include "SettingsPage.xaml.h"
#if __has_include("SettingsPage.g.cpp")
#include "SettingsPage.g.cpp"
#endif

#include "Services/Dialogs.h"
#include "Services/Notifications.h"
#include "Services/Sounds.h"
#include "Shell.h"
#include "ViewModels/AppState.h"
#include "ViewModels/MediaSessionVm.h"
#include "Version.g.h"

using namespace winrt;
using namespace winrt::Microsoft::UI::Xaml;
using namespace winrt::Microsoft::UI::Xaml::Controls;

namespace winrt::Clepsy::implementation {

namespace {
constexpr wchar_t const* kThemes[] = {L"System", L"Light", L"Dark"};
}

void SettingsPage::InitializeComponent() {
    SettingsPageT<SettingsPage>::InitializeComponent();
    const auto theme = State().Settings().Theme();
    int index = 0;
    for (int i = 0; i < 3; ++i)
        if (theme == kThemes[i]) index = i;
    ThemeBox().SelectedIndex(index);
    // Say what the switch can't do here rather than promise it.
    if (clepsy::Notifications::ReadDoNotDisturb() != clepsy::DoNotDisturb::Unknown) {
        AlarmsInDoNotDisturbText().Text(
            L"When off, an alarm stays silent while Do Not Disturb is on and waits in the notification center. It rings "
            L"if Do Not Disturb is turned off first. After you quit Clepsy, alarms count as reminders, and your Windows "
            L"notification settings decide whether reminders still ring.");
        TimersInDoNotDisturbText().Text(
            L"When off, a finished timer stays silent while Do Not Disturb is on and waits in the notification center. It "
            L"rings if Do Not Disturb is turned off first. After you quit Clepsy, timers count as reminders, and your "
            L"Windows notification settings decide whether reminders still ring.");
    } else {
        AlarmsInDoNotDisturbText().Text(
            L"When off, alarm notifications count as reminders, and your Windows notification settings decide whether they "
            L"show. Clepsy still plays the sound: this version of Windows doesn't tell it when Do Not Disturb is on.");
        TimersInDoNotDisturbText().Text(
            L"When off, timer notifications count as reminders, and your Windows notification settings decide whether they "
            L"show. Clepsy still plays the sound: this version of Windows doesn't tell it when Do Not Disturb is on.");
    }
    VersionText().Text(L"Version " CLEPSY_VERSION_WSTRING);
}

void SettingsPage::ThemeBox_SelectionChanged(IInspectable const&, SelectionChangedEventArgs const&) {
    if (const int i = ThemeBox().SelectedIndex(); i >= 0 && i < 3) State().Settings().Theme(kThemes[i]);
}

void SettingsPage::NotificationSettings_Click(IInspectable const&, RoutedEventArgs const&) {
    clepsy::shell::OpenUri(L"ms-settings:sound");
}

} // namespace winrt::Clepsy::implementation
