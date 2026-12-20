#include "pch.h"
#include "MediaSession.h"

#include <systemmediatransportcontrolsinterop.h>

namespace clepsy {

using namespace winrt::Windows::Media;

MediaSession::MediaSession(HWND owner, winrt::Microsoft::UI::Dispatching::DispatcherQueue ui,
                           std::function<void(MediaButton)> onButton) {
    try {
        auto interop = winrt::get_activation_factory<SystemMediaTransportControls,
                                                     ISystemMediaTransportControlsInterop>();
        winrt::check_hresult(interop->GetForWindow(
            owner, winrt::guid_of<SystemMediaTransportControls>(), winrt::put_abi(smtc_)));

        smtc_.IsPlayEnabled(true);
        smtc_.IsPauseEnabled(true);
        smtc_.IsStopEnabled(true);
        smtc_.IsNextEnabled(false);
        smtc_.IsPreviousEnabled(false);

        // ButtonPressed fires on a worker thread; hop to the UI thread.
        buttonToken_ = smtc_.ButtonPressed(
            [ui, onButton](const SystemMediaTransportControls&,
                           const SystemMediaTransportControlsButtonPressedEventArgs& args) {
                MediaButton b;
                switch (args.Button()) {
                case SystemMediaTransportControlsButton::Play: b = MediaButton::Play; break;
                case SystemMediaTransportControlsButton::Pause: b = MediaButton::Pause; break;
                case SystemMediaTransportControlsButton::Stop: b = MediaButton::Stop; break;
                default: return;
                }
                ui.TryEnqueue([onButton, b] { onButton(b); });
            });
        // Enabled only while there is a timer to show, so an idle Clepsy never
        // takes the play/pause key away from the user's music player.
        smtc_.IsEnabled(false);
    } catch (const winrt::hresult_error&) {
        smtc_ = nullptr; // media integration is optional; the app still works
    }
}

MediaSession::~MediaSession() {
    if (smtc_) {
        smtc_.ButtonPressed(buttonToken_);
        smtc_.IsEnabled(false);
    }
}

void MediaSession::show(const Snapshot& s) {
    if (!smtc_) return;
    const bool fresh = !shown_;
    if (fresh) smtc_.IsEnabled(true);
    shown_ = true;
    if (fresh || s.running != last_.running)
        smtc_.PlaybackStatus(s.running ? MediaPlaybackStatus::Playing : MediaPlaybackStatus::Paused);

    if (fresh || s.title != last_.title || s.subtitle != last_.subtitle) {
        auto updater = smtc_.DisplayUpdater();
        updater.Type(MediaPlaybackType::Music);
        auto music = updater.MusicProperties();
        music.Title(s.title);
        music.Artist(s.subtitle);
        music.AlbumTitle(L"Clepsy");
        updater.Update();
    }

    // While playing, the flyout moves the position on by itself: push the timeline
    // only when it would otherwise be wrong (started, paused, length changed, a jump).
    const auto now = SteadyClock::now();
    bool timeline = fresh || s.running != last_.running || s.length != last_.length;
    if (!timeline) {
        const Duration expected =
            last_.position + (s.running ? std::chrono::duration_cast<Duration>(now - timelineAt_) : Duration{0});
        timeline = std::chrono::abs(s.position - expected) > std::chrono::milliseconds{1500};
    }
    if (timeline) {
        using winrt::Windows::Foundation::TimeSpan;
        SystemMediaTransportControlsTimelineProperties props;
        const auto end = s.length.count() > 0 ? s.length : s.position;
        props.StartTime(TimeSpan{0});
        props.MinSeekTime(TimeSpan{0});
        props.EndTime(std::chrono::duration_cast<TimeSpan>(end));
        props.MaxSeekTime(std::chrono::duration_cast<TimeSpan>(end));
        props.Position(std::chrono::duration_cast<TimeSpan>(s.position));
        smtc_.UpdateTimelineProperties(props);
        timelineAt_ = now;
        last_.position = s.position;
    }
    last_.title = s.title;
    last_.subtitle = s.subtitle;
    last_.running = s.running;
    last_.length = s.length;
}

void MediaSession::clear() {
    if (!smtc_ || !shown_) return;
    shown_ = false;
    smtc_.PlaybackStatus(MediaPlaybackStatus::Closed);
    smtc_.DisplayUpdater().ClearAll();
    smtc_.IsEnabled(false);
}

} // namespace clepsy
