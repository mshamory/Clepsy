#include "pch.h"
#include "Notifications.h"

#include "Shell.h"

#include <notificationactivationcallback.h>
#include <winrt/Windows.Data.Xml.Dom.h>
#include <winrt/Windows.UI.Notifications.h>

#include <thread>

using namespace winrt;
using namespace winrt::Windows::UI::Notifications;

namespace clepsy {

namespace {

// Must match SetCurrentProcessExplicitAppUserModelID in main.cpp.
constexpr wchar_t kAumid[] = L"Clepsy.Clepsy";
constexpr wchar_t kGroup[] = L"ringing";
constexpr wchar_t kScheduledGroup[] = L"closed"; // shown by Windows while Clepsy isn't running
// The COM class Windows calls when a notification or one of its buttons is clicked.
constexpr GUID kActivatorClsid = {0x8caa5f85, 0x5bb0, 0x4a8d, {0xba, 0xb3, 0x5e, 0x78, 0xc2, 0xc0, 0x9b, 0x26}};
constexpr wchar_t kActivatorClsidText[] = L"{8CAA5F85-5BB0-4A8D-BAB3-5E78C2C09B26}";

void Report(wchar_t const* where) {
    std::wstring text = std::wstring{L"Clepsy notifications: "} + where;
    try {
        throw;
    } catch (hresult_error const& e) {
        text += std::format(L" failed: 0x{:08X} {}", static_cast<uint32_t>(e.code()), std::wstring{e.message()});
    } catch (...) {
        text += L" failed";
    }
    OutputDebugStringW((text + L"\n").c_str());
}

bool SetValue(std::wstring const& key, wchar_t const* name, std::wstring const& value) {
    return RegSetKeyValueW(HKEY_CURRENT_USER, key.c_str(), name, REG_SZ, value.c_str(),
                           static_cast<DWORD>((value.size() + 1) * sizeof(wchar_t))) == ERROR_SUCCESS;
}

// An unpackaged app tells Windows its notification name, icon and activator
// in the current user's registry (no admin rights, no Start menu shortcut).
bool RegisterIdentity() {
    wchar_t exe[MAX_PATH]{};
    GetModuleFileNameW(nullptr, exe, MAX_PATH);
    const std::wstring app = std::wstring{L"Software\\Classes\\AppUserModelId\\"} + kAumid;
    const std::wstring server = std::wstring{L"Software\\Classes\\CLSID\\"} + kActivatorClsidText + L"\\LocalServer32";
    return SetValue(app, L"DisplayName", L"Clepsy") && SetValue(app, L"IconUri", shell::BesideExe(L"Assets\\AppIcon.png")) &&
           SetValue(app, L"CustomActivator", kActivatorClsidText) &&
           // If a notification outlives Clepsy (a crash), clicking it starts Clepsy.
           SetValue(server, nullptr, std::format(L"\"{}\"", exe));
}

// "action=snooze&id=5"
std::pair<std::wstring, TimerId> Parse(std::wstring_view args) {
    std::wstring action;
    TimerId id = 0;
    while (!args.empty()) {
        const auto amp = args.find(L'&');
        const std::wstring_view pair = args.substr(0, amp);
        args = amp == std::wstring_view::npos ? std::wstring_view{} : args.substr(amp + 1);
        const auto eq = pair.find(L'=');
        if (eq == std::wstring_view::npos) continue;
        const auto key = pair.substr(0, eq), value = pair.substr(eq + 1);
        if (key == L"action") action = value;
        if (key == L"id") {
            try {
                id = static_cast<TimerId>(std::stoull(std::wstring{value}));
            } catch (...) {
            }
        }
    }
    return {action, id};
}

// The snooze-length picker, preselecting `minutes` (added to the choices if missing).
std::wstring SnoozeInput(int minutes);

std::wstring Xml(std::wstring_view text) {
    std::wstring out;
    for (wchar_t c : text) {
        switch (c) {
        case L'&': out += L"&amp;"; break;
        case L'<': out += L"&lt;"; break;
        case L'>': out += L"&gt;"; break;
        case L'"': out += L"&quot;"; break;
        default: out += c;
        }
    }
    return out;
}

// The activation arguments and the snooze length picked on the notification (0: none).
using ClickHandler = std::function<void(std::wstring_view, int)>;

constexpr int kSnoozeChoices[] = {5, 10, 15, 30, 60};

struct Activator : implements<Activator, INotificationActivationCallback> {
    explicit Activator(std::weak_ptr<ClickHandler> handler) : handler_(std::move(handler)) {}
    HRESULT __stdcall Activate(LPCWSTR, LPCWSTR args, NOTIFICATION_USER_INPUT_DATA const* data, ULONG count) noexcept override {
        int minutes = 0;
        for (ULONG i = 0; data && i < count; ++i)
            if (data[i].Key && data[i].Value && std::wstring_view{data[i].Key} == L"snooze") minutes = _wtoi(data[i].Value);
        if (auto h = handler_.lock()) (*h)(args ? args : L"", minutes);
        return S_OK;
    }
    std::weak_ptr<ClickHandler> handler_;
};

struct ActivatorFactory : implements<ActivatorFactory, IClassFactory> {
    explicit ActivatorFactory(std::weak_ptr<ClickHandler> handler) : handler_(std::move(handler)) {}
    HRESULT __stdcall CreateInstance(IUnknown* outer, REFIID iid, void** result) noexcept override {
        *result = nullptr;
        if (outer) return CLASS_E_NOAGGREGATION;
        return make<Activator>(handler_).as<IUnknown>()->QueryInterface(iid, result);
    }
    HRESULT __stdcall LockServer(BOOL) noexcept override { return S_OK; }
    std::weak_ptr<ClickHandler> handler_;
};

std::wstring SnoozeInput(int minutes) {
    std::vector<int> choices(std::begin(kSnoozeChoices), std::end(kSnoozeChoices));
    if (minutes > 0 && std::ranges::find(choices, minutes) == choices.end()) {
        choices.push_back(minutes);
        std::ranges::sort(choices);
    }
    std::wstring xml = std::format(LR"(<input id="snooze" type="selection" defaultInput="{}">)", minutes);
    for (int m : choices)
        xml += std::format(LR"(<selection id="{}" content="{}"/>)", m,
                           m == 60 ? std::wstring{L"1 hour"} : std::format(L"{} minutes", m));
    return xml + L"</input>";
}

std::wstring ToastXml(TimerId id, Notifications::Content const& c, std::wstring const& audio, std::wstring const& buttons) {
    // Both scenarios keep the toast on screen until it is answered; "reminder" needs
    // a button that doesn't open the app for that (activationType background or system).
    return std::format(LR"(<toast scenario="{}" launch="action=open&amp;id={}">)"
                       LR"(<visual><binding template="ToastGeneric"><text>{}</text><text>{}</text></binding></visual>)"
                       LR"({}<actions>{}{}</actions></toast>)",
                       c.style.insistent ? L"alarm" : L"reminder", id, Xml(c.title), Xml(c.body), audio, SnoozeInput(c.snoozeMinutes),
                       buttons);
}

Windows::Data::Xml::Dom::XmlDocument Document(std::wstring const& xml) {
    Windows::Data::Xml::Dom::XmlDocument doc;
    doc.LoadXml(xml);
    return doc;
}

// Scheduled toasts carry their time in the tag, "1798200000-5".
std::wstring ScheduledTag(WallTime at, TimerId id) { return std::format(L"{}-{}", at.time_since_epoch().count(), id); }

void CancelScheduled(ToastNotifier const& notifier) {
    try {
        for (auto const& toast : notifier.GetScheduledToastNotifications()) {
            if (toast.Group() != kScheduledGroup) continue;
            // One the user snoozed on the notification is due at another time than its tag
            // says. Clepsy doesn't know about that snooze, so leave it to Windows.
            const auto at = std::chrono::floor<std::chrono::seconds>(clock::to_sys(toast.DeliveryTime()));
            if (std::wstring_view{toast.Tag()}.starts_with(std::format(L"{}-", at.time_since_epoch().count())))
                notifier.RemoveFromSchedule(toast);
        }
    } catch (...) {
        Report(L"cancel scheduled");
    }
}

void Schedule(ToastNotifier const& notifier, std::vector<Notifications::Scheduled> const& upcoming) {
    // Windows refuses times that have passed.
    const WallTime soonest = Instant::now().wall + std::chrono::seconds{2};
    for (auto const& s : upcoming) {
        try {
            const WallTime at = std::max(s.at, soonest);
            // Windows does the snoozing and dismissing: Clepsy needn't start for it.
            ScheduledToastNotification toast{
                Document(ToastXml(s.id, s.content, std::format(LR"(<audio src="{}" loop="true"/>)", Xml(s.soundUri)),
                                  LR"(<action content="Snooze" arguments="snooze" hint-inputId="snooze" activationType="system"/>)"
                                  LR"(<action content="Dismiss" arguments="dismiss" activationType="system"/>)")),
                clock::from_sys(at)};
            toast.Tag(ScheduledTag(at, s.id));
            toast.Group(kScheduledGroup);
            notifier.AddToSchedule(toast);
        } catch (...) {
            Report(L"schedule");
        }
    }
}

} // namespace

struct Notifications::Impl {
    std::shared_ptr<ClickHandler> handler;
    DWORD cookie = 0;
    ToastNotifier notifier{nullptr};
    IToastNotificationManagerForUser3 mode{nullptr}; // null where Windows doesn't have it
    event_token modeChanged{};
};

DoNotDisturb Notifications::ReadDoNotDisturb() {
    try {
        // Added in Windows 11 (10.0.23504); older versions have no documented way to ask.
        auto mode = ToastNotificationManager::GetDefault().try_as<IToastNotificationManagerForUser3>();
        if (!mode) return DoNotDisturb::Unknown;
        return mode.NotificationMode() == ToastNotificationMode::Unrestricted ? DoNotDisturb::Off : DoNotDisturb::On;
    } catch (...) {
        return DoNotDisturb::Unknown;
    }
}

Notifications::Notifications(Microsoft::UI::Dispatching::DispatcherQueue ui, Handler onAction, std::function<void()> dndChanged)
    : ui_(std::move(ui)), onAction_(std::move(onAction)), dndChanged_(std::move(dndChanged)), impl_(std::make_unique<Impl>()) {
    try {
        if (!RegisterIdentity()) throw hresult_access_denied{L"registry"};
        // Clicks arrive through COM; act on them on the UI thread, and not at all
        // once Clepsy is shutting down (the weak handler has expired).
        impl_->handler = std::make_shared<ClickHandler>([this](std::wstring_view args, int minutes) {
            auto [action, id] = Parse(args);
            const Action kind = action == L"snooze"      ? Action::Snooze
                                : action == L"dismiss"   ? Action::Dismiss
                                : action == L"addminute" ? Action::AddMinute
                                                         : Action::Open;
            std::weak_ptr<ClickHandler> alive = impl_->handler;
            ui_.TryEnqueue([this, alive, id, kind, minutes] {
                if (alive.lock()) onAction_(id, kind, minutes);
            });
        });
        check_hresult(CoRegisterClassObject(kActivatorClsid, make<ActivatorFactory>(impl_->handler).as<IUnknown>().get(),
                                            CLSCTX_LOCAL_SERVER, REGCLS_MULTIPLEUSE, &impl_->cookie));
        impl_->notifier = ToastNotificationManager::CreateToastNotifier(kAumid);
        available_ = true;
        CancelScheduled(impl_->notifier);
    } catch (...) {
        Report(L"register");
        available_ = false;
        return;
    }
    try {
        impl_->mode = ToastNotificationManager::GetDefault().try_as<IToastNotificationManagerForUser3>();
        if (impl_->mode)
            impl_->modeChanged = impl_->mode.NotificationModeChanged(
                [this, ui = ui_, alive = std::weak_ptr<ClickHandler>{impl_->handler}](auto&&, auto&&) {
                    ui.TryEnqueue([this, alive] {
                        if (alive.lock()) dndChanged_();
                    });
                });
    } catch (...) {
        Report(L"watch do not disturb");
    }
}

Notifications::~Notifications() {
    impl_->handler.reset();
    try {
        if (impl_->mode && impl_->modeChanged) impl_->mode.NotificationModeChanged(impl_->modeChanged);
    } catch (...) {
    }
    if (impl_->cookie) CoRevokeClassObject(impl_->cookie);
}

void Notifications::HandOver(std::vector<Scheduled> const& upcoming) {
    if (!available_) return;
    shown_.clear();
    // On a worker thread, waited for: when Windows ends the session this runs inside
    // WM_ENDSESSION, sent from another process, and COM refuses calls out of a thread
    // that is handling such a message (RPC_E_CANTCALLOUT_ININPUTSYNCCALL).
    std::thread([&upcoming] {
        try {
            init_apartment();
            {
                auto notifier = ToastNotificationManager::CreateToastNotifier(kAumid);
                try {
                    ToastNotificationManager::History().Clear(kAumid);
                } catch (...) {
                }
                CancelScheduled(notifier);
                Schedule(notifier, upcoming);
            }
            uninit_apartment();
        } catch (...) {
            Report(L"hand over");
        }
    }).join();
}

bool Notifications::ClearAll() {
    try {
        auto notifier = ToastNotificationManager::CreateToastNotifier(kAumid);
        for (auto const& toast : notifier.GetScheduledToastNotifications()) notifier.RemoveFromSchedule(toast);
        ToastNotificationManager::History().Clear(kAumid);
        return true;
    } catch (...) {
        Report(L"clear all");
        return false;
    }
}

void Notifications::Show(TimerId id, Content const& content) {
    if (!available_) return;
    try {
        auto button = [id](wchar_t const* text, wchar_t const* action) {
            return std::format(LR"(<action content="{}" arguments="action={}&amp;id={}" activationType="background"/>)", text,
                               action, id);
        };
        ToastNotification toast{Document(ToastXml(id, content, LR"(<audio silent="true"/>)",
                                                  button(L"Snooze", L"snooze") +
                                                      (content.alarm ? L"" : button(L"+1 min", L"addminute")) +
                                                      button(L"Dismiss", L"dismiss")))};
        toast.Tag(to_hstring(id));
        toast.Group(kGroup);
        toast.SuppressPopup(!content.style.popup);
        // Replacing one that is on screen with a quiet one would leave it there.
        if (const auto it = shown_.find(id); it != shown_.end() && it->second.popup && !content.style.popup)
            ToastNotificationManager::History().Remove(to_hstring(id), kGroup, kAumid);
        impl_->notifier.Show(toast);
        shown_[id] = content.style;
    } catch (...) {
        Report(L"show");
    }
}

void Notifications::Remove(TimerId id) {
    if (!shown_.erase(id) || !available_) return;
    try {
        ToastNotificationManager::History().Remove(to_hstring(id), kGroup, kAumid);
    } catch (...) {
    }
}

} // namespace clepsy
