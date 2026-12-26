#include "pch.h"
#include "Scheduler.h"

#include <icu.h>

namespace clepsy {

namespace {

constexpr wchar_t kClassName[] = L"Clepsy.Scheduler";
constexpr UINT kWakeMessage = WM_APP + 2;

std::wstring ZoneKey() {
    DYNAMIC_TIME_ZONE_INFORMATION info{};
    if (GetDynamicTimeZoneInformation(&info) == TIME_ZONE_ID_INVALID) return {};
    return info.TimeZoneKeyName;
}

// Relative due times are negative, in 100 ns units.
LARGE_INTEGER Relative(Duration d) {
    LARGE_INTEGER due;
    due.QuadPart = -std::max<long long>(1, d.count() * 10'000);
    return due;
}

// Absolute due times are positive FILETIMEs (UTC, 100 ns since 1601).
LARGE_INTEGER Absolute(WallTime t) {
    constexpr long long kEpochDelta = 11'644'473'600LL; // 1601-01-01 to 1970-01-01, in seconds
    LARGE_INTEGER due;
    due.QuadPart = (t.time_since_epoch().count() + kEpochDelta) * 10'000'000LL;
    return due;
}

} // namespace

Scheduler::Scheduler(std::function<void()> wake, std::function<void(Change)> systemChanged)
    : wake_(std::move(wake)), systemChanged_(std::move(systemChanged)), zoneKey_(ZoneKey()) {
    const HINSTANCE instance = GetModuleHandleW(nullptr);
    WNDCLASSEXW wc{sizeof(wc)};
    wc.lpfnWndProc = WndProc;
    wc.hInstance = instance;
    wc.lpszClassName = kClassName;
    RegisterClassExW(&wc); // fails harmlessly if already registered
    // A real (hidden) top-level window: message-only windows don't get
    // WM_TIMECHANGE, WM_SETTINGCHANGE or WM_POWERBROADCAST.
    hwnd_ = CreateWindowExW(WS_EX_TOOLWINDOW, kClassName, L"Clepsy scheduler", WS_POPUP, 0, 0, 0, 0, nullptr, nullptr,
                            instance, this);

    // High resolution (Windows 10 1803+) so frame-rate wakeups are on time; such a
    // timer can't be coalesced, so slower wakeups use a plain one with a tolerance.
    fine_ = CreateWaitableTimerExW(nullptr, nullptr, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS);
    coarse_ = CreateWaitableTimerExW(nullptr, nullptr, 0, TIMER_ALL_ACCESS);
    if (!fine_) fine_ = CreateWaitableTimerExW(nullptr, nullptr, 0, TIMER_ALL_ACCESS);
    alarm_ = CreateWaitableTimerExW(nullptr, nullptr, 0, TIMER_ALL_ACCESS);
    fineWait_ = CreateThreadpoolWait(OnSignaled, hwnd_, nullptr);
    coarseWait_ = CreateThreadpoolWait(OnSignaled, hwnd_, nullptr);
    alarmWait_ = CreateThreadpoolWait(OnSignaled, hwnd_, nullptr);
}

Scheduler::~Scheduler() {
    KeepAwake(false);
    for (PTP_WAIT wait : {fineWait_, coarseWait_, alarmWait_}) {
        if (!wait) continue;
        SetThreadpoolWait(wait, nullptr, nullptr);
        WaitForThreadpoolWaitCallbacks(wait, TRUE);
        CloseThreadpoolWait(wait);
    }
    for (HANDLE timer : {fine_, coarse_, alarm_}) {
        if (!timer) continue;
        CancelWaitableTimer(timer);
        CloseHandle(timer);
    }
    if (hwnd_) DestroyWindow(hwnd_);
}

void Scheduler::WakeIn(std::optional<Duration> delay, Duration tolerance) {
    // One request at a time: disarm both, then arm the one that fits.
    for (auto [timer, wait] : {std::pair{fine_, fineWait_}, std::pair{coarse_, coarseWait_}}) {
        if (!timer || !wait) continue;
        CancelWaitableTimer(timer);
        SetThreadpoolWait(wait, nullptr, nullptr);
    }
    if (!delay) return;
    const bool coarse = tolerance > Duration{0} && coarse_ && coarseWait_;
    HANDLE timer = coarse ? coarse_ : fine_;
    PTP_WAIT wait = coarse ? coarseWait_ : fineWait_;
    if (!timer || !wait) return;
    const LARGE_INTEGER due = Relative(*delay);
    if (!SetWaitableTimerEx(timer, &due, 0, nullptr, nullptr, nullptr, coarse ? static_cast<ULONG>(tolerance.count()) : 0))
        SetWaitableTimer(timer, &due, 0, nullptr, nullptr, FALSE);
    SetThreadpoolWait(wait, timer, nullptr);
}

void Scheduler::WakeAt(std::optional<WallTime> at, bool resume) {
    if (!alarm_ || !alarmWait_) return;
    if (at == alarmAt_ && resume == alarmResume_) return;
    alarmAt_ = at;
    alarmResume_ = resume;
    if (!at) {
        CancelWaitableTimer(alarm_);
        SetThreadpoolWait(alarmWait_, nullptr, nullptr);
        return;
    }
    const LARGE_INTEGER due = Absolute(*at);
    // With fResume the timer is still set when the PC can't wake from it
    // (GetLastError() == ERROR_NOT_SUPPORTED); it then fires on the next resume.
    SetWaitableTimer(alarm_, &due, 0, nullptr, nullptr, resume);
    SetThreadpoolWait(alarmWait_, alarm_, nullptr);
}

void Scheduler::KeepAwake(bool on) {
    if (on == awake_) return;
    awake_ = on;
    SetThreadExecutionState(on ? ES_CONTINUOUS | ES_SYSTEM_REQUIRED | ES_DISPLAY_REQUIRED : ES_CONTINUOUS);
}

const std::chrono::time_zone* Scheduler::LocalZone() {
    // The C++ runtime (through ICU) caches the zone it found at startup, so map
    // Windows' current zone to its IANA name ourselves.
    const std::wstring key = ZoneKey();
    if (!key.empty()) {
        UChar id[128]{};
        UErrorCode status = U_ZERO_ERROR;
        const int32_t length = ucal_getTimeZoneIDForWindowsID(reinterpret_cast<const UChar*>(key.c_str()),
                                                              static_cast<int32_t>(key.size()), nullptr, id,
                                                              static_cast<int32_t>(std::size(id)), &status);
        if (U_SUCCESS(status) && length > 0) {
            std::string name;
            for (int32_t i = 0; i < length; ++i) name.push_back(static_cast<char>(id[i]));
            try {
                return std::chrono::locate_zone(name);
            } catch (...) {
            }
        }
    }
    try {
        return std::chrono::current_zone();
    } catch (...) {
        return std::chrono::locate_zone("UTC");
    }
}

void Scheduler::CheckTimeZone() {
    std::wstring key = ZoneKey();
    if (key == zoneKey_) return;
    zoneKey_ = std::move(key);
    systemChanged_(Change::TimeZone);
}

void CALLBACK Scheduler::OnSignaled(PTP_CALLBACK_INSTANCE, void* context, PTP_WAIT, TP_WAIT_RESULT) {
    // A thread-pool thread: hand the wakeup to the UI thread. If the window is
    // already gone this fails, which is what we want.
    PostMessageW(static_cast<HWND>(context), kWakeMessage, 0, 0);
}

LRESULT CALLBACK Scheduler::WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_NCCREATE) {
        auto* self = static_cast<Scheduler*>(reinterpret_cast<CREATESTRUCTW*>(lp)->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
    }
    auto* self = reinterpret_cast<Scheduler*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    if (!self) return DefWindowProcW(hwnd, msg, wp, lp);

    switch (msg) {
    case kWakeMessage: self->wake_(); return 0;
    case WM_TIMECHANGE:
        // Also sent when the time zone changes; tell the two apart.
        self->CheckTimeZone();
        self->systemChanged_(Change::Clock);
        return 0;
    case WM_SETTINGCHANGE: self->CheckTimeZone(); break;
    case WM_POWERBROADCAST:
        if (wp == PBT_APMRESUMEAUTOMATIC || wp == PBT_APMRESUMESUSPEND) self->systemChanged_(Change::Resume);
        return TRUE;
    case WM_ENDSESSION:
        if (wp) self->systemChanged_(Change::SessionEnd);
        return 0;
    case WM_NCDESTROY: SetWindowLongPtrW(hwnd, GWLP_USERDATA, 0); break;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

} // namespace clepsy
