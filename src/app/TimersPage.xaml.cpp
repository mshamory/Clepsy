#include "pch.h"
#include "TimersPage.xaml.h"
#if __has_include("TimersPage.g.cpp")
#include "TimersPage.g.cpp"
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

void TimersPage::AddTimer_Click(IInspectable const&, RoutedEventArgs const&) { clepsy::dialogs::AddTimer(); }

// Quick-start buttons carry "minutes|name" in their Tag.
void TimersPage::Quick_Click(IInspectable const& sender, RoutedEventArgs const&) {
    const std::wstring tag{unbox_value_or<hstring>(sender.as<Button>().Tag(), L"")};
    const auto bar = tag.find(L'|');
    if (bar == std::wstring::npos) return;
    const int minutes = std::stoi(tag.substr(0, bar));
    clepsy::ui::State().CreateTimer(tag.substr(bar + 1), std::chrono::minutes{minutes}, true);
}

} // namespace winrt::Clepsy::implementation
