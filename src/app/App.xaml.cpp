#include "pch.h"
#include "App.xaml.h"

#include "MainWindow.xaml.h"
#include "Services/QuitCommand.h"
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

    // A second launch (see main.cpp) brings this window forward instead of opening another,
    // or quits Clepsy if it was started with --quit.
    Microsoft::Windows::AppLifecycle::AppInstance::GetCurrent().Activated([ui](auto&&, auto const& args) {
        auto launch = args.Data().template try_as<Windows::ApplicationModel::Activation::ILaunchActivatedEventArgs>();
        const bool quit = launch && clepsy::quit_command::IsIn(std::wstring{launch.Arguments()});
        ui.TryEnqueue([quit] {
            auto& state = clepsy::ui::State();
            if (!quit) clepsy::shell::BringToFront();
            else if (state.QuitRequested) state.QuitRequested();
        });
    });
}

} // namespace winrt::Clepsy::implementation
