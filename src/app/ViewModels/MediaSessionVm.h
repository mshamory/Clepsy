#pragma once

#include "MediaSessionVm.g.h"
#include "Observable.h"
#include "core/Instant.h"

namespace winrt::Clepsy::implementation {

using GsmtcSession = Windows::Media::Control::GlobalSystemMediaTransportControlsSession;

// One app's media session as Windows reports it (the same ones the volume
// flyout shows). Session events arrive on worker threads and are marshalled
// to the UI thread.
struct MediaSessionVm : MediaSessionVmT<MediaSessionVm>, clepsy::ui::Observable<MediaSessionVm> {
    MediaSessionVm(GsmtcSession const& session, Microsoft::UI::Dispatching::DispatcherQueue const& ui);
    ~MediaSessionVm();

    hstring AppName() const { return appName_; }
    hstring Title() const { return title_; }
    hstring Artist() const { return artist_; }
    hstring AlbumLine() const { return albumLine_; }
    Microsoft::UI::Xaml::Media::ImageSource Thumbnail() const { return thumbnail_; }
    hstring Status() const { return status_; }
    hstring StatusLine() const { return appName_ + L"  \u00b7  " + status_; }
    bool IsPlaying() const { return playing_; }
    bool IsFocused() const { return focused_; }
    bool CanPlayPause() const { return canPlayPause_; }
    bool CanNext() const { return canNext_; }
    bool CanPrevious() const { return canPrevious_; }
    bool CanShuffle() const { return canShuffle_; }
    bool CanRepeat() const { return canRepeat_; }
    bool CanSeek() const { return canSeek_; }
    bool IsShuffle() const { return shuffle_; }
    Windows::Media::MediaPlaybackAutoRepeatMode RepeatMode() const { return repeat_; }
    hstring PlaybackType() const { return playbackType_; }
    hstring ShuffleLabel() const { return shuffle_ ? L"Shuffle on" : L"Shuffle off"; }
    hstring RepeatLabel() const;
    hstring RateLabel() const;
    bool HasTimeline() const { return hasTimeline_; }
    double PositionSeconds() const { return positionSeconds_; }
    double DurationSeconds() const { return durationSeconds_; }
    hstring PositionText() const { return positionText_; }
    hstring RemainingText() const { return remainingText_; }
    hstring DurationText() const { return durationText_; }

    // App-side API.
    void Initialize(); // subscribe to session events; call right after make<>
    GsmtcSession const& Session() const { return session_; }
    void SetFocused(bool value) { Set(focused_, value, L"IsFocused"); }
    void Tick();
    // Time left in the current track, or nothing when the app publishes no timeline.
    std::optional<clepsy::Duration> Remaining() const;
    std::function<void()> PlayingChanged;

    Windows::Foundation::IAsyncOperation<bool> TogglePlayPauseAsync();
    Windows::Foundation::IAsyncOperation<bool> PauseAsync();
    Windows::Foundation::IAsyncOperation<bool> PlayAsync();
    Windows::Foundation::IAsyncOperation<bool> NextAsync();
    Windows::Foundation::IAsyncOperation<bool> PreviousAsync();
    Windows::Foundation::IAsyncOperation<bool> ToggleShuffleAsync();
    Windows::Foundation::IAsyncOperation<bool> CycleRepeatAsync();
    Windows::Foundation::IAsyncOperation<bool> SeekAsync(double seconds);

private:
    fire_and_forget RefreshPropertiesAsync();
    void RefreshPlayback();
    void RefreshTimeline();
    Windows::Foundation::TimeSpan CurrentPosition(winrt::clock::time_point now) const;
    static hstring ResolveAppName(hstring const& aumid);

    GsmtcSession session_;
    Microsoft::UI::Dispatching::DispatcherQueue ui_;
    GsmtcSession::MediaPropertiesChanged_revoker propsRevoker_;
    GsmtcSession::PlaybackInfoChanged_revoker playbackRevoker_;
    GsmtcSession::TimelinePropertiesChanged_revoker timelineRevoker_;
    int propertiesVersion_ = 0;

    Windows::Foundation::TimeSpan start_{}, end_{}, position_{};
    winrt::clock::time_point positionUpdated_{};

    hstring appName_, title_, artist_, albumLine_, status_{L"Stopped"}, playbackType_;
    Microsoft::UI::Xaml::Media::ImageSource thumbnail_{nullptr};
    bool playing_ = false, focused_ = false;
    bool canPlayPause_ = false, canNext_ = false, canPrevious_ = false, canShuffle_ = false, canRepeat_ = false,
         canSeek_ = false, shuffle_ = false;
    Windows::Media::MediaPlaybackAutoRepeatMode repeat_ = Windows::Media::MediaPlaybackAutoRepeatMode::None;
    double rate_ = 1;
    bool hasTimeline_ = false;
    double positionSeconds_ = 0, durationSeconds_ = 1;
    hstring positionText_{L"0:00"}, remainingText_, durationText_;
};

} // namespace winrt::Clepsy::implementation
