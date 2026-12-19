#include "pch.h"
#include "NowPlayingPage.xaml.h"
#if __has_include("NowPlayingPage.g.cpp")
#include "NowPlayingPage.g.cpp"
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

void NowPlayingPage::Shuffle_Click(IInspectable const&, RoutedEventArgs const&) { clepsy::media_commands::Shuffle(); }
void NowPlayingPage::Previous_Click(IInspectable const&, RoutedEventArgs const&) { clepsy::media_commands::Previous(); }
void NowPlayingPage::PlayPause_Click(IInspectable const&, RoutedEventArgs const&) { clepsy::media_commands::PlayPause(); }
void NowPlayingPage::Next_Click(IInspectable const&, RoutedEventArgs const&) { clepsy::media_commands::Next(); }
void NowPlayingPage::Repeat_Click(IInspectable const&, RoutedEventArgs const&) { clepsy::media_commands::Repeat(); }
void NowPlayingPage::Position_ValueChanged(IInspectable const& sender, Primitives::RangeBaseValueChangedEventArgs const& e) {
    clepsy::media_commands::SeekIfUserMoved(sender.as<Slider>(), e.NewValue());
}

void NowPlayingPage::Overlay_Click(IInspectable const&, RoutedEventArgs const&) {
    if (auto session = State().Media().Focused()) clepsy::shell::ShowOverlay(session);
}

void NowPlayingPage::Session_Tapped(IInspectable const& sender, Input::TappedRoutedEventArgs const&) {
    if (auto s = sender.as<FrameworkElement>().Tag().try_as<Clepsy::MediaSessionVm>()) clepsy::ui::State().MediaImpl().Focus(s);
}

void NowPlayingPage::SessionPlay_Click(IInspectable const& sender, RoutedEventArgs const&) {
    if (auto s = sender.as<FrameworkElement>().Tag().try_as<Clepsy::MediaSessionVm>())
        get_self<MediaSessionVm>(s)->TogglePlayPauseAsync();
}

void NowPlayingPage::SleepPreset_Click(IInspectable const& sender, RoutedEventArgs const&) {
    const auto tag = unbox_value_or<hstring>(sender.as<FrameworkElement>().Tag(), L"");
    if (!tag.empty()) clepsy::ui::State().SleepImpl().Choose(std::stoi(std::wstring{tag}));
}

void NowPlayingPage::SleepStart_Click(IInspectable const&, RoutedEventArgs const&) {
    clepsy::ui::State().SleepImpl().StartOrCancel();
}

} // namespace winrt::Clepsy::implementation
