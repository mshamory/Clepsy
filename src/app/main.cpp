#include "pch.h"
#include "App.xaml.h"
#include "Services/Identity.h"
#include "Services/Notifications.h"
#include "Services/QuitCommand.h"
#include "Services/StartMenu.h"

#include <shobjidl_core.h>

using namespace winrt;
using namespace winrt::Microsoft::Windows::AppLifecycle;

// Single instance: a second launch hands its activation to the running Clepsy
// (which comes to the front) and exits.
static bool RedirectToRunningInstance() {
    auto main = AppInstance::FindOrRegisterForKey(clepsy::identity::InstanceKey());
    if (main.IsCurrent()) return false;

    auto args = AppInstance::GetCurrent().GetActivatedEventArgs();
    // Don't block the STA thread on the async call: wait for it on a worker.
    std::thread([&] {
        try {
            main.RedirectActivationToAsync(args).get();
        } catch (...) {
        }
    }).join();
    return true;
}

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int) {
    init_apartment(apartment_type::single_threaded);
    // Groups Clepsy's windows and its media-flyout session under one identity.
    SetCurrentProcessExplicitAppUserModelID(clepsy::identity::Aumid());

    if (clepsy::quit_command::IsIn(GetCommandLineW())) return clepsy::quit_command::Run();
    // For the uninstaller, once Clepsy has quit: nothing may ring after it is gone.
    if (clepsy::quit_command::IsIn(GetCommandLineW(), L"--clear-notifications"))
        return clepsy::Notifications::ClearAll() ? 0 : 1;
    if (RedirectToRunningInstance()) return 0;
    clepsy::start_menu::EnsureShortcut();

    Microsoft::UI::Xaml::Application::Start([](auto&&) { make<Clepsy::implementation::App>(); });
    return 0;
}
