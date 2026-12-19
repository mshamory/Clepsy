#include "pch.h"
#include "MediaSessionVm.h"
#if __has_include("MediaSessionVm.g.cpp")
#include "MediaSessionVm.g.cpp"
#endif

#include "Services/Fmt.h"

using namespace winrt::Windows::Media;
using namespace winrt::Windows::Media::Control;
using namespace winrt::Windows::Foundation;

namespace winrt::Clepsy::implementation {

namespace {

clepsy::Duration ToMs(TimeSpan t) { return std::chrono::duration_cast<clepsy::Duration>(t); }

} // namespace

MediaSessionVm::MediaSessionVm(GsmtcSession const& session, Microsoft::UI::Dispatching::DispatcherQueue const& ui)
    : session_(session), ui_(ui), appName_(ResolveAppName(session.SourceAppUserModelId())) {}

void MediaSessionVm::Initialize() {
    auto weak = get_weak();
    auto onUi = [weak, ui = ui_](auto member) {
        ui.TryEnqueue([weak, member] {
            if (auto self = weak.get()) member(*self);
        });
    };
    propsRevoker_ = session_.MediaPropertiesChanged(auto_revoke, [onUi](auto&&, auto&&) {
        onUi([](MediaSessionVm& s) { s.RefreshPropertiesAsync(); });
    });
    playbackRevoker_ = session_.PlaybackInfoChanged(auto_revoke, [onUi](auto&&, auto&&) {
        onUi([](MediaSessionVm& s) { s.RefreshPlayback(); });
    });
    timelineRevoker_ = session_.TimelinePropertiesChanged(auto_revoke, [onUi](auto&&, auto&&) {
        onUi([](MediaSessionVm& s) { s.RefreshTimeline(); });
    });
    RefreshPlayback();
    RefreshTimeline();
    RefreshPropertiesAsync();
}

MediaSessionVm::~MediaSessionVm() = default;

hstring MediaSessionVm::RepeatLabel() const {
    switch (repeat_) {
    case MediaPlaybackAutoRepeatMode::List: return L"Repeat: list";
    case MediaPlaybackAutoRepeatMode::Track: return L"Repeat: track";
    default: return L"Repeat off";
    }
}

hstring MediaSessionVm::RateLabel() const {
    std::wstring s = std::format(L"{:.2f}", rate_);
    while (s.size() > 3 && s.back() == L'0') s.pop_back(); // 1.00 -> 1.0, 1.25 stays
    return hstring{s + L"\u00d7"};
}

TimeSpan MediaSessionVm::CurrentPosition(winrt::clock::time_point now) const {
    TimeSpan position = position_;
    if (playing_ && positionUpdated_ != winrt::clock::time_point{}) {
        const auto drift = now - positionUpdated_;
        position += std::chrono::duration_cast<TimeSpan>(drift * rate_);
    }
    return position > end_ ? end_ : position;
}

std::optional<clepsy::Duration> MediaSessionVm::Remaining() const {
    if (!hasTimeline_) return std::nullopt;
    return ToMs(end_ - CurrentPosition(winrt::clock::now()));
}

void MediaSessionVm::Tick() {
    if (!hasTimeline_) return;
    const TimeSpan position = CurrentPosition(winrt::clock::now()) - start_;
    const TimeSpan duration = end_ - start_;
    const double seconds = std::round(std::chrono::duration<double>(position).count() * 10) / 10;
    Set(positionSeconds_, seconds, L"PositionSeconds");
    Set(positionText_, hstring{clepsy::fmt::MediaTime(ToMs(position))}, L"PositionText");
    Set(remainingText_, hstring{L"\u2212" + clepsy::fmt::MediaTime(ToMs(duration - position))}, L"RemainingText");
}

fire_and_forget MediaSessionVm::RefreshPropertiesAsync() {
    auto strong = get_strong();
    const int version = ++propertiesVersion_;
    GlobalSystemMediaTransportControlsSessionMediaProperties props{nullptr};
    try {
        props = co_await session_.TryGetMediaPropertiesAsync();
    } catch (...) {
        co_return;
    }
    if (version != propertiesVersion_ || !props) co_return;

    Set(title_, props.Title().empty() ? hstring{L"Unknown title"} : props.Title(), L"Title");
    Set(artist_, props.Artist(), L"Artist");
    std::wstring album{props.AlbumTitle()};
    if (props.TrackNumber() > 0) {
        if (!album.empty()) album += L"  \u00b7  ";
        album += props.AlbumTrackCount() > 0 ? std::format(L"Track {} of {}", props.TrackNumber(), props.AlbumTrackCount())
                                             : std::format(L"Track {}", props.TrackNumber());
    }
    Set(albumLine_, hstring{album}, L"AlbumLine");
    hstring type;
    if (auto t = props.PlaybackType()) {
        switch (t.Value()) {
        case MediaPlaybackType::Music: type = L"Music"; break;
        case MediaPlaybackType::Video: type = L"Video"; break;
        case MediaPlaybackType::Image: type = L"Image"; break;
        default: break;
        }
    }
    Set(playbackType_, type, L"PlaybackType");

    Microsoft::UI::Xaml::Media::ImageSource image{nullptr};
    if (auto reference = props.Thumbnail()) {
        try {
            auto stream = co_await reference.OpenReadAsync();
            Microsoft::UI::Xaml::Media::Imaging::BitmapImage bitmap;
            co_await bitmap.SetSourceAsync(stream);
            image = bitmap;
        } catch (...) {
        }
    }
    if (version == propertiesVersion_) {
        thumbnail_ = image;
        Raise(L"Thumbnail");
    }
}

void MediaSessionVm::RefreshPlayback() {
    GlobalSystemMediaTransportControlsSessionPlaybackInfo info{nullptr};
    try {
        info = session_.GetPlaybackInfo();
    } catch (...) {
        return; // the session closed between the event and this call
    }
    if (!info) return;
    const auto controls = info.Controls();
    Set(canPlayPause_, controls.IsPlayPauseToggleEnabled() || controls.IsPlayEnabled() || controls.IsPauseEnabled(),
        L"CanPlayPause");
    Set(canNext_, controls.IsNextEnabled(), L"CanNext");
    Set(canPrevious_, controls.IsPreviousEnabled(), L"CanPrevious");
    Set(canShuffle_, controls.IsShuffleEnabled(), L"CanShuffle");
    Set(canRepeat_, controls.IsRepeatEnabled(), L"CanRepeat");
    Set(canSeek_, controls.IsPlaybackPositionEnabled(), L"CanSeek");
    if (Set(shuffle_, info.IsShuffleActive() ? info.IsShuffleActive().Value() : false, L"IsShuffle"))
        Raise(L"ShuffleLabel");
    if (Set(repeat_, info.AutoRepeatMode() ? info.AutoRepeatMode().Value() : MediaPlaybackAutoRepeatMode::None,
            L"RepeatMode"))
        Raise(L"RepeatLabel");
    const double rate = info.PlaybackRate() && info.PlaybackRate().Value() > 0 ? info.PlaybackRate().Value() : 1.0;

    // Re-anchor interpolation before the playing state flips.
    position_ = CurrentPosition(winrt::clock::now());
    positionUpdated_ = winrt::clock::now();
    if (Set(rate_, rate, L"PlaybackRate")) Raise(L"RateLabel");

    hstring status;
    switch (info.PlaybackStatus()) {
    case GlobalSystemMediaTransportControlsSessionPlaybackStatus::Playing: status = L"Playing"; break;
    case GlobalSystemMediaTransportControlsSessionPlaybackStatus::Paused: status = L"Paused"; break;
    case GlobalSystemMediaTransportControlsSessionPlaybackStatus::Changing: status = L"Loading"; break;
    case GlobalSystemMediaTransportControlsSessionPlaybackStatus::Opened: status = L"Ready"; break;
    default: status = L"Stopped"; break;
    }
    if (Set(status_, status, L"Status")) Raise(L"StatusLine");
    const bool playing = info.PlaybackStatus() == GlobalSystemMediaTransportControlsSessionPlaybackStatus::Playing;
    if (Set(playing_, playing, L"IsPlaying") && PlayingChanged) PlayingChanged();
}

void MediaSessionVm::RefreshTimeline() {
    GlobalSystemMediaTransportControlsSessionTimelineProperties timeline{nullptr};
    try {
        timeline = session_.GetTimelineProperties();
    } catch (...) {
        return;
    }
    if (!timeline) {
        Set(hasTimeline_, false, L"HasTimeline");
        return;
    }
    start_ = timeline.StartTime();
    end_ = timeline.EndTime();
    position_ = timeline.Position();
    positionUpdated_ = timeline.LastUpdatedTime();
    Set(hasTimeline_, end_ > start_, L"HasTimeline");
    if (hasTimeline_) {
        // Move the position before the length so a bound slider never clamps
        // the old position to the new end.
        Tick();
        Set(durationSeconds_, std::max(1.0, std::chrono::duration<double>(end_ - start_).count()), L"DurationSeconds");
        Set(durationText_, hstring{clepsy::fmt::MediaTime(ToMs(end_ - start_))}, L"DurationText");
    }
}

// The source app can close or refuse at any moment, so every command is "try".
#define CLEPSY_TRY_SESSION(call)                                                                                     \
    auto strong = get_strong();                                                                                      \
    try {                                                                                                            \
        co_return co_await session_.call;                                                                            \
    } catch (...) {                                                                                                  \
        co_return false;                                                                                             \
    }

IAsyncOperation<bool> MediaSessionVm::TogglePlayPauseAsync() { CLEPSY_TRY_SESSION(TryTogglePlayPauseAsync()) }
IAsyncOperation<bool> MediaSessionVm::PauseAsync() { CLEPSY_TRY_SESSION(TryPauseAsync()) }
IAsyncOperation<bool> MediaSessionVm::PlayAsync() { CLEPSY_TRY_SESSION(TryPlayAsync()) }
IAsyncOperation<bool> MediaSessionVm::NextAsync() { CLEPSY_TRY_SESSION(TrySkipNextAsync()) }
IAsyncOperation<bool> MediaSessionVm::PreviousAsync() { CLEPSY_TRY_SESSION(TrySkipPreviousAsync()) }
IAsyncOperation<bool> MediaSessionVm::ToggleShuffleAsync() { CLEPSY_TRY_SESSION(TryChangeShuffleActiveAsync(!shuffle_)) }

IAsyncOperation<bool> MediaSessionVm::CycleRepeatAsync() {
    const auto next = repeat_ == MediaPlaybackAutoRepeatMode::None   ? MediaPlaybackAutoRepeatMode::List
                      : repeat_ == MediaPlaybackAutoRepeatMode::List ? MediaPlaybackAutoRepeatMode::Track
                                                                     : MediaPlaybackAutoRepeatMode::None;
    CLEPSY_TRY_SESSION(TryChangeAutoRepeatModeAsync(next))
}

IAsyncOperation<bool> MediaSessionVm::SeekAsync(double seconds) {
    const auto target = start_ + std::chrono::duration_cast<TimeSpan>(std::chrono::duration<double>(seconds));
    CLEPSY_TRY_SESSION(TryChangePlaybackPositionAsync(target.count()))
}

#undef CLEPSY_TRY_SESSION

hstring MediaSessionVm::ResolveAppName(hstring const& aumid) {
    try {
        if (auto info = Windows::ApplicationModel::AppInfo::GetFromAppUserModelId(aumid)) {
            auto name = info.DisplayInfo().DisplayName();
            if (!name.empty()) return name;
        }
    } catch (...) {
        // Unpackaged apps (Spotify.exe and friends) have no AppInfo.
    }
    std::wstring fallback{aumid};
    if (auto bang = fallback.rfind(L'!'); bang != std::wstring::npos) fallback = fallback.substr(bang + 1);
    if (fallback.size() > 4 && _wcsicmp(fallback.c_str() + fallback.size() - 4, L".exe") == 0)
        fallback.resize(fallback.size() - 4);
    if (fallback.empty()) return L"Unknown app";
    fallback[0] = static_cast<wchar_t>(towupper(fallback[0]));
    return hstring{fallback};
}

} // namespace winrt::Clepsy::implementation
