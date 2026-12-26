#pragma once

#include "MediaService.g.h"
#include "Observable.h"

namespace winrt::Clepsy::implementation {

// Tracks every media session Windows knows about. Focused is the session
// Clepsy's player controls: the system's current session until the user picks
// another one.
struct MediaService : MediaServiceT<MediaService>, clepsy::ui::Observable<MediaService> {
    MediaService();

    Windows::Foundation::Collections::IObservableVector<Clepsy::MediaSessionVm> Sessions() const { return sessions_; }
    int32_t SessionCount() const { return static_cast<int32_t>(sessions_.Size()); }
    Clepsy::MediaSessionVm Focused() const { return focused_; }
    bool HasFocused() const { return focused_ != nullptr; }
    hstring SummaryText() const;

    // App-side API.
    fire_and_forget InitializeAsync(Microsoft::UI::Dispatching::DispatcherQueue ui);
    void Tick();
    void Focus(Clepsy::MediaSessionVm const& session);
    // Raised (on the UI thread) when any session starts or stops playing.
    std::function<void(Clepsy::MediaSessionVm const&)> PlayingChanged;
    // A session turned up that was playing already.
    std::function<void()> PlayingAppeared;

private:
    void Sync();
    void SyncCurrent();
    void SetFocused(Clepsy::MediaSessionVm const& session);
    Clepsy::MediaSessionVm Current() const;

    Windows::Media::Control::GlobalSystemMediaTransportControlsSessionManager manager_{nullptr};
    Microsoft::UI::Dispatching::DispatcherQueue ui_{nullptr};
    Windows::Foundation::Collections::IObservableVector<Clepsy::MediaSessionVm> sessions_;
    Clepsy::MediaSessionVm focused_{nullptr};
    bool userPicked_ = false;
};

} // namespace winrt::Clepsy::implementation
