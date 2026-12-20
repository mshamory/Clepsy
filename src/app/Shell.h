#pragma once

#include <winrt/Clepsy.h>

// Window-level actions shared by pages and controls.
namespace clepsy::shell {

void SetMainWindow(winrt::Clepsy::MainWindow const& window);
winrt::Clepsy::MainWindow MainWindow();
void Navigate(std::wstring_view page);
void BringToFront();
winrt::Microsoft::UI::Xaml::ElementTheme MainTheme();

void ShowOverlay(winrt::Clepsy::TimerVm const& timer);
void ShowOverlay(winrt::Clepsy::MediaSessionVm const& session);
void CloseOverlays();
// Whether a compact overlay is open (it shows live times, so Clepsy keeps updating them).
bool OverlaysOpen();

void OpenUri(wchar_t const* uri);

// Absolute path of a file next to Clepsy.exe (unpackaged apps have no ms-appx for AppWindow.SetIcon).
std::wstring BesideExe(wchar_t const* relative);

} // namespace clepsy::shell

// Transport actions on the focused media session, shared by the player surfaces.
namespace clepsy::media_commands {

void PlayPause();
void Next();
void Previous();
void Shuffle();
void Repeat();
// The slider's value follows playback every frame. It's a user seek only when the slider has
// focus (the user clicked, dragged or used the keyboard on it) and the value jumped away from
// the session's own position.
void SeekIfUserMoved(winrt::Microsoft::UI::Xaml::Controls::Slider const& slider, double value);

} // namespace clepsy::media_commands
