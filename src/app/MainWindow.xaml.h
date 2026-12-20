#pragma once

#include "MainWindow.g.h"

namespace winrt::Clepsy::implementation {

struct MainWindow : MainWindowT<MainWindow> {
    MainWindow() = default;
    void InitializeComponent();

    Clepsy::AppState State() const { return Clepsy::AppState::Current(); }
    void Navigate(hstring const& page);
    void BringToFront();

    void Nav_SelectionChanged(Microsoft::UI::Xaml::Controls::NavigationView const&,
                              Microsoft::UI::Xaml::Controls::NavigationViewSelectionChangedEventArgs const& args);
    void DismissAlert_Click(Windows::Foundation::IInspectable const&, Microsoft::UI::Xaml::RoutedEventArgs const&);
    void SnoozeAlert_Click(Windows::Foundation::IInspectable const&, Microsoft::UI::Xaml::RoutedEventArgs const&);
    void SearchBox_TextChanged(Microsoft::UI::Xaml::Controls::AutoSuggestBox const& sender,
                               Microsoft::UI::Xaml::Controls::AutoSuggestBoxTextChangedEventArgs const& args);
    void SearchBox_SuggestionChosen(Microsoft::UI::Xaml::Controls::AutoSuggestBox const& sender,
                                    Microsoft::UI::Xaml::Controls::AutoSuggestBoxSuggestionChosenEventArgs const& args);
    void SearchBox_QuerySubmitted(Microsoft::UI::Xaml::Controls::AutoSuggestBox const& sender,
                                  Microsoft::UI::Xaml::Controls::AutoSuggestBoxQuerySubmittedEventArgs const& args);

private:
    struct SearchResult {
        hstring text;
        std::wstring page;
        Windows::Foundation::IInspectable item;
    };

    std::vector<SearchResult> Search(std::wstring const& query) const;
    void Open(SearchResult const& result);
    void ApplyTheme();
    void UpdateCaptionButtonColors();
    void UpdateTitleBarRegions();

    std::vector<SearchResult> results_;
    bool quitting_ = false; // set by "Quit Clepsy": close for real instead of hiding to the tray
};

} // namespace winrt::Clepsy::implementation

namespace winrt::Clepsy::factory_implementation {
struct MainWindow : MainWindowT<MainWindow, implementation::MainWindow> {};
} // namespace winrt::Clepsy::factory_implementation
