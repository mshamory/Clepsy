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
    smtc_.IsEnabled(true);
    shown_ = true;
    smtc_.PlaybackStatus(s.running ? MediaPlaybackStatus::Playing : MediaPlaybackStatus::Paused);

    auto updater = smtc_.DisplayUpdater();
    updater.Type(MediaPlaybackType::Music);
    auto music = updater.MusicProperties();
    music.Title(s.title);
    music.Artist(s.subtitle);
    music.AlbumTitle(L"Clepsy");
    updater.Update();

    using winrt::Windows::Foundation::TimeSpan;
    SystemMediaTransportControlsTimelineProperties timeline;
    const auto end = s.length.count() > 0 ? s.length : s.position;
    timeline.StartTime(TimeSpan{0});
    timeline.MinSeekTime(TimeSpan{0});
    timeline.EndTime(std::chrono::duration_cast<TimeSpan>(end));
    timeline.MaxSeekTime(std::chrono::duration_cast<TimeSpan>(end));
    timeline.Position(std::chrono::duration_cast<TimeSpan>(s.position));
    smtc_.UpdateTimelineProperties(timeline);
}

void MediaSession::clear() {
    if (!smtc_ || !shown_) return;
    shown_ = false;
    smtc_.PlaybackStatus(MediaPlaybackStatus::Closed);
    smtc_.DisplayUpdater().ClearAll();
    smtc_.IsEnabled(false);
}

} // namespace clepsy
