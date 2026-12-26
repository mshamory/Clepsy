#include "pch.h"
#include "QuitCommand.h"

#include "Identity.h"

#include <shellapi.h>

using namespace winrt;
using namespace winrt::Microsoft::Windows::AppLifecycle;

namespace clepsy::quit_command {

namespace {
constexpr DWORD kAttemptMs = 3000;
constexpr int kAttempts = 5;
} // namespace

bool IsIn(std::wstring const& commandLine, wchar_t const* argument) {
    if (commandLine.empty()) return false; // CommandLineToArgvW would return our own exe path
    int count = 0;
    PWSTR* args = CommandLineToArgvW(commandLine.c_str(), &count);
    if (!args) return false;
    const bool found = std::any_of(args, args + count, [=](PWSTR arg) { return _wcsicmp(arg, argument) == 0; });
    LocalFree(args);
    return found;
}

int Run() {
    // Look for the running instance without registering for its key, so a Clepsy started
    // meanwhile never hands its launch to this short-lived process.
    AppInstance running{nullptr};
    for (auto const& instance : AppInstance::GetInstances())
        if (instance.Key() == identity::InstanceKey()) running = instance;
    if (!running) return 0;

    handle process{OpenProcess(SYNCHRONIZE, FALSE, running.ProcessId())};
    if (!process) return GetLastError() == ERROR_INVALID_PARAMETER ? 0 : 1; // already gone, or not ours to wait for

    // The running Clepsy sees this process's --quit argument (App.xaml.cpp). Ask again if nothing
    // happens: a Clepsy that is still starting up isn't listening yet. The request runs on its
    // own thread because it never completes if Clepsy hangs or exits first.
    auto args = AppInstance::GetCurrent().GetActivatedEventArgs();
    for (int i = 0; i < kAttempts; ++i) {
        std::thread([running, args] {
            try {
                running.RedirectActivationToAsync(args).get();
            } catch (...) {
            }
        }).detach();
        if (WaitForSingleObject(process.get(), kAttemptMs) == WAIT_OBJECT_0) return 0;
    }
    return 1;
}

} // namespace clepsy::quit_command
