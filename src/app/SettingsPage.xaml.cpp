#include "pch.h"
#include "SettingsPage.xaml.h"
#if __has_include("SettingsPage.g.cpp")
#include "SettingsPage.g.cpp"
#endif

#include "Services/Dialogs.h"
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
    VersionText().Text(L"Version " CLEPSY_VERSION_WSTRING);
}

void SettingsPage::ThemeBox_SelectionChanged(IInspectable const&, SelectionChangedEventArgs const&) {
    if (const int i = ThemeBox().SelectedIndex(); i >= 0 && i < 3) State().Settings().Theme(kThemes[i]);
}

void SettingsPage::NotificationSettings_Click(IInspectable const&, RoutedEventArgs const&) {
    clepsy::shell::OpenUri(L"ms-settings:sound");
}

} // namespace winrt::Clepsy::implementation
