#include "pch.h"
#include "MainWindow.xaml.h"
#if __has_include("MainWindow.g.cpp")
#include "MainWindow.g.cpp"
#endif

#include "Controls/Icons.h"
#include "Services/Dialogs.h"
#include "Shell.h"
#include "ViewModels/AppState.h"

using namespace winrt;
using namespace winrt::Microsoft::UI;
using namespace winrt::Microsoft::UI::Xaml;
using namespace winrt::Microsoft::UI::Xaml::Controls;
using namespace winrt::Microsoft::UI::Windowing;

namespace winrt::Clepsy::implementation {

namespace {

HWND WindowHandle(MainWindow& window) {
    HWND hwnd{};
    window.get_strong().as<::IWindowNative>()->get_WindowHandle(&hwnd);
    return hwnd;
}

bool Contains(std::wstring_view text, std::wstring const& query) {
    return FindNLSStringEx(LOCALE_NAME_USER_DEFAULT, FIND_FROMSTART | LINGUISTIC_IGNORECASE, text.data(),
                           static_cast<int>(text.size()), query.data(), static_cast<int>(query.size()), nullptr,
                           nullptr, nullptr, 0) >= 0;
}

std::wstring Trim(std::wstring_view s) {
    const auto first = s.find_first_not_of(L" \t");
    if (first == std::wstring_view::npos) return {};
    return std::wstring{s.substr(first, s.find_last_not_of(L" \t") - first + 1)};
}

} // namespace

void MainWindow::InitializeComponent() {
    MainWindowT<MainWindow>::InitializeComponent();

    auto& state = clepsy::ui::State();
    const HWND hwnd = WindowHandle(*this);

    if (Composition::SystemBackdrops::MicaController::IsSupported()) SystemBackdrop(Media::MicaBackdrop{});
    else SystemBackdrop(Media::DesktopAcrylicBackdrop{});
    ExtendsContentIntoTitleBar(true);
    SetTitleBar(AppTitleBar());
    auto titleBar = AppWindow().TitleBar();
    titleBar.PreferredHeightOption(TitleBarHeightOption::Tall);
    titleBar.ButtonBackgroundColor(Colors::Transparent());
    titleBar.ButtonInactiveBackgroundColor(Colors::Transparent());
    AppWindow().SetIcon(clepsy::shell::BesideExe(L"Assets\\AppIcon.ico"));

    const double scale = GetDpiForWindow(hwnd) / 96.0;
    AppWindow().Resize({static_cast<int32_t>(1280 * scale), static_cast<int32_t>(800 * scale)});

    // Segoe Fluent Icons, the same glyphs the rest of the app uses (Controls/Icons.cpp).
    NavOverview().Icon(clepsy::icons::FontIcon(L"Overview"));
    NavTimers().Icon(clepsy::icons::FontIcon(L"Timer"));
    NavAlarms().Icon(clepsy::icons::FontIcon(L"Alarm"));
    NavStopwatch().Icon(clepsy::icons::FontIcon(L"Stopwatch"));
    NavNowPlaying().Icon(clepsy::icons::FontIcon(L"Music"));
    NavSettings().Icon(clepsy::icons::FontIcon(L"Settings"));

    Root().ActualThemeChanged([this](auto&&, auto&&) { UpdateCaptionButtonColors(); });
    AppTitleBar().Loaded([this](auto&&, auto&&) { UpdateTitleBarRegions(); });
    AppTitleBar().SizeChanged([this](auto&&, auto&&) { UpdateTitleBarRegions(); });
    // Closing hides the window while "keep running in the notification area" is on, so
    // timers and alarms keep ringing; the tray icon brings it back or quits.
    AppWindow().Closing([this](auto&&, Microsoft::UI::Windowing::AppWindowClosingEventArgs const& args) {
        if (quitting_ || !clepsy::ui::State().Settings().CloseToTray()) return;
        args.Cancel(true);
        clepsy::ui::State().SaveNow();
        // Hiding inside the Closing handler is ignored; do it once the close is cancelled.
        DispatcherQueue().TryEnqueue([weak = get_weak()] {
            if (auto self = weak.get()) self->AppWindow().Hide();
        });
    });
    // Clepsy updates the screen only while it's on screen: catch up and change pace
    // when the window is shown, hidden, minimised or restored.
    AppWindow().Changed([](auto&&, Microsoft::UI::Windowing::AppWindowChangedEventArgs const& args) {
        if (args.DidVisibilityChange() || args.DidPresenterChange() || args.DidSizeChange())
            clepsy::ui::State().Wake();
    });
    Closed([](auto&&, auto&&) {
        clepsy::ui::State().SaveNow();
        clepsy::ui::State().Shutdown();
        clepsy::shell::CloseOverlays();
    });
    state.OpenRequested = [this] { BringToFront(); };
    state.QuitRequested = [this] {
        quitting_ = true;
        Close();
    };

    clepsy::dialogs::SetHost(Root());
    state.AttachWindow(hwnd);
    state.ThemeChanged = [this] { ApplyTheme(); };
    ApplyTheme();

    Nav().SelectedItem(NavOverview());
}

void MainWindow::Navigate(hstring const& page) {
    auto find = [&](auto const& items) -> NavigationViewItem {
        for (auto const& i : items)
            if (auto item = i.try_as<NavigationViewItem>(); item && unbox_value_or<hstring>(item.Tag(), L"") == page)
                return item;
        return nullptr;
    };
    auto item = find(Nav().MenuItems());
    if (!item) item = find(Nav().FooterMenuItems());
    if (item) Nav().SelectedItem(item);
}

void MainWindow::BringToFront() {
    if (!AppWindow().IsVisible()) AppWindow().Show();
    if (auto presenter = AppWindow().Presenter().try_as<OverlappedPresenter>();
        presenter && presenter.State() == OverlappedPresenterState::Minimized)
        presenter.Restore();
    Activate();
    SetForegroundWindow(WindowHandle(*this));
}

void MainWindow::Nav_SelectionChanged(NavigationView const&, NavigationViewSelectionChangedEventArgs const& args) {
    auto item = args.SelectedItem().try_as<NavigationViewItem>();
    if (!item) return;
    const auto tag = unbox_value_or<hstring>(item.Tag(), L"");
    Windows::UI::Xaml::Interop::TypeName page;
    if (tag == L"overview") page = xaml_typename<Clepsy::OverviewPage>();
    else if (tag == L"timers") page = xaml_typename<Clepsy::TimersPage>();
    else if (tag == L"alarms") page = xaml_typename<Clepsy::AlarmsPage>();
    else if (tag == L"stopwatch") page = xaml_typename<Clepsy::StopwatchPage>();
    else if (tag == L"media") page = xaml_typename<Clepsy::NowPlayingPage>();
    else if (tag == L"settings") page = xaml_typename<Clepsy::SettingsPage>();
    else return;
    if (ContentFrame().CurrentSourcePageType().Name != page.Name)
        ContentFrame().Navigate(page, nullptr, Media::Animation::EntranceNavigationTransitionInfo{});
}

void MainWindow::DismissAlert_Click(Windows::Foundation::IInspectable const&, RoutedEventArgs const&) {
    clepsy::ui::State().DismissAlert();
}

void MainWindow::SnoozeAlert_Click(Windows::Foundation::IInspectable const&, RoutedEventArgs const&) {
    clepsy::ui::State().SnoozeAlert();
}

// ── Search ─────────────────────────────────────────────────────────────

std::vector<MainWindow::SearchResult> MainWindow::Search(std::wstring const& query) const {
    std::vector<SearchResult> results;
    auto state = State();
    for (auto const& t : state.Timers())
        if (Contains(t.Name(), query)) results.push_back({hstring{t.Name() + L"  \u00b7  Timer"}, L"timers", t});
    for (auto const& a : state.Alarms())
        if (Contains(a.DisplayLabel(), query) || Contains(a.TimeText(), query))
            results.push_back({hstring{Trim(std::wstring{a.DisplayLabel()} + L"  \u00b7  Alarm " + a.TimeText() + L" " +
                                            a.PeriodText())},
                               L"alarms", a});
    for (auto const& s : state.Stopwatches())
        if (Contains(s.Name(), query)) results.push_back({hstring{s.Name() + L"  \u00b7  Stopwatch"}, L"stopwatch", s});
    for (auto const& m : state.Media().Sessions())
        if (Contains(m.Title(), query) || Contains(m.Artist(), query) || Contains(m.AppName(), query))
            results.push_back({hstring{m.Title() + L"  \u00b7  " + m.AppName()}, L"media", m});
    return results;
}

void MainWindow::SearchBox_TextChanged(AutoSuggestBox const& sender, AutoSuggestBoxTextChangedEventArgs const& args) {
    if (args.Reason() != AutoSuggestionBoxTextChangeReason::UserInput) return;
    const auto query = Trim(sender.Text());
    results_ = query.empty() ? std::vector<SearchResult>{} : Search(query);
    if (results_.size() > 8) results_.resize(8);
    if (results_.empty()) {
        sender.ItemsSource(nullptr);
        return;
    }
    auto items = single_threaded_vector<Windows::Foundation::IInspectable>();
    for (auto const& r : results_) items.Append(box_value(r.text));
    sender.ItemsSource(items);
}

void MainWindow::SearchBox_SuggestionChosen(AutoSuggestBox const&, AutoSuggestBoxSuggestionChosenEventArgs const& args) {
    const auto text = unbox_value_or<hstring>(args.SelectedItem(), L"");
    for (auto const& r : results_)
        if (r.text == text) return Open(r);
}

void MainWindow::SearchBox_QuerySubmitted(AutoSuggestBox const& sender, AutoSuggestBoxQuerySubmittedEventArgs const& args) {
    std::optional<SearchResult> result;
    if (auto chosen = args.ChosenSuggestion()) {
        const auto text = unbox_value_or<hstring>(chosen, L"");
        for (auto const& r : results_)
            if (r.text == text) result = r;
    } else if (auto query = Trim(args.QueryText()); !query.empty()) {
        if (auto found = Search(query); !found.empty()) result = found.front();
    }
    if (result) {
        Open(*result);
        sender.Text(L"");
    }
}

void MainWindow::Open(SearchResult const& result) {
    if (auto stopwatch = result.item.try_as<Clepsy::StopwatchVm>()) State().SelectedStopwatch(stopwatch);
    else if (auto session = result.item.try_as<Clepsy::MediaSessionVm>()) clepsy::ui::State().MediaImpl().Focus(session);
    Navigate(hstring{result.page});
}

// ── Window chrome ──────────────────────────────────────────────────────

void MainWindow::ApplyTheme() {
    const auto theme = State().Settings().Theme();
    Root().RequestedTheme(theme == L"Light" ? ElementTheme::Light
                          : theme == L"Dark" ? ElementTheme::Dark
                                             : ElementTheme::Default);
    UpdateCaptionButtonColors();
}

void MainWindow::UpdateCaptionButtonColors() {
    const bool dark = Root().ActualTheme() == ElementTheme::Dark;
    auto bar = AppWindow().TitleBar();
    using Windows::UI::Color;
    bar.ButtonForegroundColor(dark ? Colors::White() : Colors::Black());
    bar.ButtonHoverForegroundColor(dark ? Colors::White() : Colors::Black());
    bar.ButtonHoverBackgroundColor(dark ? Color{0x15, 0xFF, 0xFF, 0xFF} : Color{0x09, 0, 0, 0});
    bar.ButtonInactiveForegroundColor(dark ? Color{0x87, 0xFF, 0xFF, 0xFF} : Color{0x72, 0, 0, 0});
}

// The title bar drags the window everywhere except over the search box.
void MainWindow::UpdateTitleBarRegions() {
    if (!AppTitleBar().XamlRoot()) return;
    const double scale = AppTitleBar().XamlRoot().RasterizationScale();
    CaptionButtonsColumn().Width(GridLengthHelper::FromPixels(AppWindow().TitleBar().RightInset() / scale));

    auto search = SearchBox();
    const auto bounds = search.TransformToVisual(nullptr).TransformBounds(
        {0, 0, static_cast<float>(search.ActualWidth()), static_cast<float>(search.ActualHeight())});
    const Windows::Graphics::RectInt32 rect{
        static_cast<int32_t>(std::lround(bounds.X * scale)), static_cast<int32_t>(std::lround(bounds.Y * scale)),
        static_cast<int32_t>(std::lround(bounds.Width * scale)), static_cast<int32_t>(std::lround(bounds.Height * scale))};
    Microsoft::UI::Input::InputNonClientPointerSource::GetForWindowId(AppWindow().Id())
        .SetRegionRects(Microsoft::UI::Input::NonClientRegionKind::Passthrough, {rect});
}

} // namespace winrt::Clepsy::implementation
