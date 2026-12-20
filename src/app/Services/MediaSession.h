#pragma once

#include "core/Instant.h"

#include <windows.h>

#include <winrt/Microsoft.UI.Dispatching.h>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Media.h>

#include <functional>
#include <string>

namespace clepsy {

enum class MediaButton { Play, Pause, Stop };

// Presents one timer as a "now playing" session in the Windows media flyout
// (volume/quick-settings overlay, lock screen), and receives hardware media
// keys / headset buttons through SystemMediaTransportControls. Buttons are
// delivered on the UI thread.
class MediaSession {
public:
    MediaSession(HWND owner, winrt::Microsoft::UI::Dispatching::DispatcherQueue ui,
                 std::function<void(MediaButton)> onButton);
    ~MediaSession();
    MediaSession(const MediaSession&) = delete;
    MediaSession& operator=(const MediaSession&) = delete;

    [[nodiscard]] bool available() const { return smtc_ != nullptr; }

    struct Snapshot {
        std::wstring title;    // timer label
        std::wstring subtitle; // e.g. "Ends at 10:58 PM"
        bool running = false;
        Duration position{};   // elapsed
        Duration length{};     // total (countdown) or zero (stopwatch)
    };

    void show(const Snapshot& s);
    void clear();

private:
    winrt::Windows::Media::SystemMediaTransportControls smtc_{nullptr};
    winrt::event_token buttonToken_{};
    bool shown_ = false;
    // What the flyout already shows, so unchanged parts aren't pushed again: every
    // update goes to the media service and on to every app watching media sessions.
    Snapshot last_{};
    SteadyClock::time_point timelineAt_{};
};

} // namespace clepsy
