#include "pch.h"
#include "Notifications.h"

#include "Shell.h"

#include <notificationactivationcallback.h>
#include <winrt/Windows.Data.Xml.Dom.h>
#include <winrt/Windows.UI.Notifications.h>

using namespace winrt;
using namespace winrt::Windows::UI::Notifications;

namespace clepsy {

namespace {

// Must match SetCurrentProcessExplicitAppUserModelID in main.cpp.
constexpr wchar_t kAumid[] = L"Clepsy.Clepsy";
constexpr wchar_t kGroup[] = L"ringing";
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

} // namespace

struct Notifications::Impl {
    std::shared_ptr<ClickHandler> handler;
    DWORD cookie = 0;
    ToastNotifier notifier{nullptr};
};

Notifications::Notifications(Microsoft::UI::Dispatching::DispatcherQueue ui, Handler onAction)
    : ui_(std::move(ui)), onAction_(std::move(onAction)), impl_(std::make_unique<Impl>()) {
    try {
        if (!RegisterIdentity()) throw hresult_access_denied{L"registry"};
        // Clicks arrive through COM; act on them on the UI thread, and not at all
        // once Clepsy is shutting down (the weak handler has expired).
        impl_->handler = std::make_shared<ClickHandler>([this](std::wstring_view args, int minutes) {
            auto [action, id] = Parse(args);
            const Action kind = action == L"snooze" ? Action::Snooze : action == L"dismiss" ? Action::Dismiss : Action::Open;
            std::weak_ptr<ClickHandler> alive = impl_->handler;
            ui_.TryEnqueue([this, alive, id, kind, minutes] {
                if (alive.lock()) onAction_(id, kind, minutes);
            });
        });
        check_hresult(CoRegisterClassObject(kActivatorClsid, make<ActivatorFactory>(impl_->handler).as<IUnknown>().get(),
                                            CLSCTX_LOCAL_SERVER, REGCLS_MULTIPLEUSE, &impl_->cookie));
        impl_->notifier = ToastNotificationManager::CreateToastNotifier(kAumid);
        available_ = true;
    } catch (...) {
        Report(L"register");
        available_ = false;
    }
}

Notifications::~Notifications() {
    impl_->handler.reset();
    if (impl_->cookie) CoRevokeClassObject(impl_->cookie);
    if (!available_) return;
    try {
        ToastNotificationManager::History().Clear(kAumid);
    } catch (...) {
    }
}

void Notifications::Show(TimerId id, std::wstring const& title, std::wstring const& body, int snoozeMinutes) {
    if (!available_) return;
    try {
        // scenario="alarm": stays on screen until answered. Silent: Clepsy plays the sound.
        const std::wstring xml = std::format(
            LR"(<toast scenario="alarm" launch="action=open&amp;id={0}">)"
            LR"(<visual><binding template="ToastGeneric"><text>{1}</text><text>{2}</text></binding></visual>)"
            LR"(<audio silent="true"/>)"
            LR"(<actions>{3})"
            LR"(<action content="Snooze" arguments="action=snooze&amp;id={0}" activationType="foreground"/>)"
            LR"(<action content="Dismiss" arguments="action=dismiss&amp;id={0}" activationType="foreground"/>)"
            LR"(</actions></toast>)",
            id, Xml(title), Xml(body), SnoozeInput(snoozeMinutes));
        Windows::Data::Xml::Dom::XmlDocument doc;
        doc.LoadXml(xml);
        ToastNotification toast{doc};
        toast.Tag(to_hstring(id));
        toast.Group(kGroup);
        impl_->notifier.Show(toast);
        shown_.insert(id);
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
