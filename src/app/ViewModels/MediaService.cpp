#include "pch.h"
#include "MediaService.h"
#if __has_include("MediaService.g.cpp")
#include "MediaService.g.cpp"
#endif

#include "MediaSessionVm.h"
#include "Services/Identity.h"

using namespace winrt::Windows::Media::Control;

namespace winrt::Clepsy::implementation {

namespace {

// Clepsy publishes its own SMTC session for running timers; that one belongs
// in the media flyout but not in Clepsy's own list of "other apps".
bool IsOwnSession(GlobalSystemMediaTransportControlsSession const& s) {
    std::wstring id{s.SourceAppUserModelId()};
    auto endsWith = [&](std::wstring_view suffix) {
        return id.size() >= suffix.size() &&
               _wcsicmp(id.c_str() + id.size() - suffix.size(), std::wstring(suffix).c_str()) == 0;
    };
    return id == clepsy::identity::Aumid() || endsWith(L"Clepsy.exe");
}

} // namespace

MediaService::MediaService() : sessions_(single_threaded_observable_vector<Clepsy::MediaSessionVm>()) {}

hstring MediaService::SummaryText() const {
    const uint32_t n = sessions_.Size();
    std::wstring s = n == 0 ? L"No media sessions from Windows"
                     : n == 1 ? L"1 media session from Windows"
                              : std::format(L"{} media sessions from Windows", n);
    if (focused_) s += L"  \u00b7  controlling " + std::wstring{focused_.AppName()};
    return hstring{s};
}

fire_and_forget MediaService::InitializeAsync(Microsoft::UI::Dispatching::DispatcherQueue ui) {
    auto strong = get_strong();
    ui_ = ui;
    try {
        manager_ = co_await GlobalSystemMediaTransportControlsSessionManager::RequestAsync();
    } catch (...) {
        co_return; // media sessions unavailable; the player shows "Nothing is playing"
    }
    auto weak = get_weak();
    manager_.SessionsChanged([weak, ui](auto&&, auto&&) {
        ui.TryEnqueue([weak] {
            if (auto self = weak.get()) self->Sync();
        });
    });
    manager_.CurrentSessionChanged([weak, ui](auto&&, auto&&) {
        ui.TryEnqueue([weak] {
            if (auto self = weak.get()) self->SyncCurrent();
        });
    });
    Sync();
}

void MediaService::Tick() {
    for (auto const& s : sessions_) get_self<MediaSessionVm>(s)->Tick();
}

void MediaService::Focus(Clepsy::MediaSessionVm const& session) {
    userPicked_ = session != nullptr;
    SetFocused(session ? session : Current());
}

Clepsy::MediaSessionVm MediaService::Current() const {
    GlobalSystemMediaTransportControlsSession current{nullptr};
    try {
        if (manager_) current = manager_.GetCurrentSession();
    } catch (...) {
    }
    for (auto const& s : sessions_)
        if (current && get_self<MediaSessionVm>(s)->Session() == current) return s;
    return sessions_.Size() > 0 ? sessions_.GetAt(0) : nullptr;
}

void MediaService::Sync() {
    if (!manager_) return;
    std::vector<GlobalSystemMediaTransportControlsSession> live;
    try {
        for (auto const& s : manager_.GetSessions())
            if (!IsOwnSession(s)) live.push_back(s);
    } catch (...) {
        return;
    }

    for (uint32_t i = sessions_.Size(); i-- > 0;) {
        const auto& session = get_self<MediaSessionVm>(sessions_.GetAt(i))->Session();
        if (std::ranges::find(live, session) == live.end()) sessions_.RemoveAt(i);
    }
    for (auto const& s : live) {
        bool known = false;
        for (auto const& vm : sessions_)
            if (get_self<MediaSessionVm>(vm)->Session() == s) known = true;
        if (known) continue;
        auto vm = make_self<MediaSessionVm>(s, ui_);
        vm->Initialize();
        auto weak = get_weak();
        Clepsy::MediaSessionVm projected = *vm;
        vm->PlayingChanged = [weak, w = make_weak(projected)] {
            auto self = weak.get();
            auto session = w.get();
            if (self && session && self->PlayingChanged) self->PlayingChanged(session);
        };
        sessions_.Append(projected);
        if (projected.IsPlaying() && PlayingAppeared) PlayingAppeared();
    }
    Raise(L"SessionCount");
    Raise(L"SummaryText");
    SyncCurrent();
}

void MediaService::SyncCurrent() {
    bool stillThere = false;
    for (auto const& s : sessions_)
        if (s == focused_) stillThere = true;
    if (!userPicked_ || !focused_ || !stillThere) {
        userPicked_ = false;
        SetFocused(Current());
    }
}

void MediaService::SetFocused(Clepsy::MediaSessionVm const& session) {
    for (auto const& s : sessions_) get_self<MediaSessionVm>(s)->SetFocused(s == session);
    if (focused_ != session) {
        focused_ = session;
        Raise(L"Focused");
        Raise(L"HasFocused");
        Raise(L"SummaryText");
    }
}

} // namespace winrt::Clepsy::implementation
