#pragma once

#include "App.xaml.g.h"

// XamlTypeInfo.g.cpp includes this header; it needs the custom (non-XAML) types used in markup.
#include "Controls/ArcRing.h"
#include "Controls/Glyph.h"
#include "Controls/RunningTemplateSelector.h"
#include "Controls/Ui.h"

namespace winrt::Clepsy::implementation {

struct App : AppT<App> {
    App();
    void OnLaunched(Microsoft::UI::Xaml::LaunchActivatedEventArgs const&);

private:
    Clepsy::MainWindow window_{nullptr};
};

} // namespace winrt::Clepsy::implementation
