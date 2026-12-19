#pragma once

#include <winrt/Clepsy.h>

// Add/edit dialogs for timers, alarms and stopwatches (ContentDialogs on the main window).
namespace clepsy::dialogs {

// The main window's root element; dialogs need its XamlRoot. Set by MainWindow.
void SetHost(winrt::Microsoft::UI::Xaml::FrameworkElement const& root);

winrt::fire_and_forget AddTimer();
winrt::fire_and_forget EditTimer(winrt::Clepsy::TimerVm timer);
winrt::fire_and_forget AddAlarm();
winrt::fire_and_forget EditAlarm(winrt::Clepsy::AlarmVm alarm);
winrt::fire_and_forget AddStopwatch(std::function<void()> then = {});
winrt::fire_and_forget RenameStopwatch(winrt::Clepsy::StopwatchVm stopwatch);

} // namespace clepsy::dialogs
