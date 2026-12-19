#include "pch.h"
#include "App.xaml.h"

#include "MainWindow.xaml.h"
#include "Shell.h"
#include "ViewModels/AppState.h"

using namespace winrt;
using namespace winrt::Microsoft::UI::Xaml;

namespace winrt::Clepsy::implementation {

App::App() {
#if defined _DEBUG && !defined DISABLE_XAML_GENERATED_BREAK_ON_UNHANDLED_EXCEPTION
    UnhandledException([](IInspectable const&, UnhandledExceptionEventArgs const& e) {
        if (IsDebuggerPresent()) {
            auto message = e.Message();
            __debugbreak();
        }
    });
#endif
}

void App::OnLaunched(LaunchActivatedEventArgs const&) {
    auto ui = Microsoft::UI::Dispatching::DispatcherQueue::GetForCurrentThread();
    clepsy::ui::State().Initialize(ui);

    window_ = make<MainWindow>();
    clepsy::shell::SetMainWindow(window_);
    window_.Activate();

    // A second launch (see main.cpp) brings this window forward instead of opening another.
    Microsoft::Windows::AppLifecycle::AppInstance::GetCurrent().Activated([ui](auto&&, auto&&) {
        ui.TryEnqueue([] { clepsy::shell::BringToFront(); });
    });
}

} // namespace winrt::Clepsy::implementation
