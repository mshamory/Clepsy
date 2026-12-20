#include "pch.h"
#include "OverlayWindow.xaml.h"
#if __has_include("OverlayWindow.g.cpp")
#include "OverlayWindow.g.cpp"
#endif

#include "Shell.h"
#include "ViewModels/AppState.h"
#include "ViewModels/MediaSessionVm.h"

using namespace winrt;
using namespace winrt::Microsoft::UI;
using namespace winrt::Microsoft::UI::Xaml;
using namespace winrt::Microsoft::UI::Windowing;

namespace {
std::vector<winrt::Clepsy::OverlayWindow> g_open;
}

namespace clepsy::shell {
bool OverlaysOpen() { return !g_open.empty(); }
} // namespace clepsy::shell

namespace winrt::Clepsy::implementation {

void OverlayWindow::InitializeComponent() {
    OverlayWindowT<OverlayWindow>::InitializeComponent();

    if (Composition::SystemBackdrops::MicaController::IsSupported()) SystemBackdrop(Media::MicaBackdrop{});
    else SystemBackdrop(Media::DesktopAcrylicBackdrop{});
    ExtendsContentIntoTitleBar(true);
    SetTitleBar(TitleRow());
    AppWindow().TitleBar().ButtonBackgroundColor(Colors::Transparent());
    AppWindow().TitleBar().ButtonInactiveBackgroundColor(Colors::Transparent());
    AppWindow().SetIcon(clepsy::shell::BesideExe(L"Assets\\AppIcon.ico"));
    Title(Caption());

    AppWindow().SetPresenter(AppWindowPresenterKind::CompactOverlay);
    HWND hwnd{};
    get_strong().as<::IWindowNative>()->get_WindowHandle(&hwnd);
    const double scale = GetDpiForWindow(hwnd) / 96.0;
    AppWindow().Resize({static_cast<int32_t>(300 * scale), static_cast<int32_t>(196 * scale)});

    Root().RequestedTheme(clepsy::shell::MainTheme());
    Closed([this](auto&&, auto&&) {
        std::erase_if(g_open, [this](auto const& w) { return get_self<OverlayWindow>(w) == this; });
        clepsy::ui::State().Wake();
    });
}

hstring OverlayWindow::Caption() const {
    if (timer_) return timer_.Name();
    if (session_) return session_.AppName();
    return L"Clepsy";
}

void OverlayWindow::TimerToggle_Click(Windows::Foundation::IInspectable const&, RoutedEventArgs const&) {
    if (timer_) timer_.Toggle();
}
void OverlayWindow::TimerReset_Click(Windows::Foundation::IInspectable const&, RoutedEventArgs const&) {
    if (timer_) timer_.Reset();
}
void OverlayWindow::TimerAddMinute_Click(Windows::Foundation::IInspectable const&, RoutedEventArgs const&) {
    if (timer_) timer_.AddMinute();
}
void OverlayWindow::MediaPlayPause_Click(Windows::Foundation::IInspectable const&, RoutedEventArgs const&) {
    if (session_) get_self<MediaSessionVm>(session_)->TogglePlayPauseAsync();
}
void OverlayWindow::MediaPrevious_Click(Windows::Foundation::IInspectable const&, RoutedEventArgs const&) {
    if (session_) get_self<MediaSessionVm>(session_)->PreviousAsync();
}
void OverlayWindow::MediaNext_Click(Windows::Foundation::IInspectable const&, RoutedEventArgs const&) {
    if (session_) get_self<MediaSessionVm>(session_)->NextAsync();
}
void OverlayWindow::OpenMain_Click(Windows::Foundation::IInspectable const&, RoutedEventArgs const&) {
    clepsy::shell::BringToFront();
    clepsy::shell::Navigate(timer_ ? L"timers" : L"media");
}

} // namespace winrt::Clepsy::implementation

namespace clepsy::shell {

namespace {
void ShowFor(winrt::Windows::Foundation::IInspectable const& item,
             std::function<winrt::Clepsy::OverlayWindow()> const& create) {
    for (auto const& w : g_open)
        if ((w.Timer() && w.Timer() == item) || (w.Session() && w.Session() == item)) {
            w.Activate();
            return;
        }
    auto window = create();
    g_open.push_back(window);
    window.Activate();
    clepsy::ui::State().Wake(); // keep its times moving
}
} // namespace

void ShowOverlay(winrt::Clepsy::TimerVm const& timer) {
    ShowFor(timer, [&] { return winrt::Clepsy::OverlayWindow{timer, nullptr}; });
}

void ShowOverlay(winrt::Clepsy::MediaSessionVm const& session) {
    ShowFor(session, [&] { return winrt::Clepsy::OverlayWindow{nullptr, session}; });
}

void CloseOverlays() {
    auto open = g_open;
    for (auto const& w : open) w.Close();
    g_open.clear();
}

} // namespace clepsy::shell
