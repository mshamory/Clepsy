#include "pch.h"
#include "Shell.h"

#include "MainWindow.xaml.h"
#include "ViewModels/AppState.h"
#include "ViewModels/MediaSessionVm.h"

using namespace winrt;

namespace clepsy::shell {

namespace {
weak_ref<Clepsy::MainWindow> g_main;
}

void SetMainWindow(Clepsy::MainWindow const& window) { g_main = make_weak(window); }

Clepsy::MainWindow MainWindow() { return g_main.get(); }

void Navigate(std::wstring_view page) {
    if (auto w = MainWindow()) w.Navigate(hstring{page});
}

void BringToFront() {
    if (auto w = MainWindow()) w.BringToFront();
}

Microsoft::UI::Xaml::ElementTheme MainTheme() {
    if (auto w = MainWindow())
        if (auto root = w.Content().try_as<Microsoft::UI::Xaml::FrameworkElement>()) return root.RequestedTheme();
    return Microsoft::UI::Xaml::ElementTheme::Default;
}

void OpenUri(wchar_t const* uri) { Windows::System::Launcher::LaunchUriAsync(Windows::Foundation::Uri{uri}); }

std::wstring BesideExe(wchar_t const* relative) {
    wchar_t path[MAX_PATH]{};
    GetModuleFileNameW(nullptr, path, MAX_PATH);
    std::wstring dir{path};
    dir.resize(dir.find_last_of(L'\\') + 1);
    return dir + relative;
}

} // namespace clepsy::shell

namespace clepsy::media_commands {

namespace {
Clepsy::implementation::MediaSessionVm* Focused() {
    auto focused = ui::State().MediaImpl().Focused();
    return focused ? get_self<Clepsy::implementation::MediaSessionVm>(focused) : nullptr;
}
} // namespace

void PlayPause() {
    if (auto* s = Focused()) s->TogglePlayPauseAsync();
}
void Next() {
    if (auto* s = Focused()) s->NextAsync();
}
void Previous() {
    if (auto* s = Focused()) s->PreviousAsync();
}
void Shuffle() {
    if (auto* s = Focused()) s->ToggleShuffleAsync();
}
void Repeat() {
    if (auto* s = Focused()) s->CycleRepeatAsync();
}

void SeekIfUserMoved(Microsoft::UI::Xaml::Controls::Slider const& slider, double value) {
    auto* s = Focused();
    if (slider.FocusState() == Microsoft::UI::Xaml::FocusState::Unfocused || !s || !s->CanSeek() ||
        std::abs(value - s->PositionSeconds()) < 1.5)
        return;
    s->SeekAsync(value);
}

} // namespace clepsy::media_commands
