#pragma once

#include "core/Instant.h"

#include <functional>
#include <optional>

namespace clepsy {

// Wakes the UI thread only when Clepsy has something to do, instead of polling:
//  - a high-resolution waitable timer for the next visible change or deadline;
//  - an absolute waitable timer at the next alarm, which follows wall-clock
//    changes by itself and can wake the PC from sleep;
//  - a hidden top-level window that hears WM_TIMECHANGE, time-zone changes and
//    resume from sleep, all of which can move alarm times.
// Create, use and destroy it on the UI thread; its callbacks run there too.
class Scheduler {
public:
    // SessionEnd: the user is signing out or shutting down; Clepsy is about to be ended.
    enum class Change { Clock, TimeZone, Resume, SessionEnd };

    Scheduler(std::function<void()> wake, std::function<void(Change)> systemChanged);
    ~Scheduler();
    Scheduler(Scheduler const&) = delete;
    Scheduler& operator=(Scheduler const&) = delete;

    // Call wake() after `delay` (replacing any earlier request), or never if
    // nullopt. `tolerance` lets Windows coalesce the wakeup with others.
    void WakeIn(std::optional<Duration> delay, Duration tolerance = Duration{0});
    // Call wake() at the wall-clock instant `at` (the next alarm). With `resume`
    // the timer also wakes the PC from sleep, if the power plan allows wake timers.
    void WakeAt(std::optional<WallTime> at, bool resume);
    // Keep the PC and the display on (for a ringing alarm after a wake from sleep,
    // when Windows would otherwise go back to sleep within a couple of minutes).
    void KeepAwake(bool on);

    // The local time zone, re-read from Windows (not the C++ runtime's cache).
    static const std::chrono::time_zone* LocalZone();

private:
    static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);
    static void CALLBACK OnSignaled(PTP_CALLBACK_INSTANCE, void* context, PTP_WAIT, TP_WAIT_RESULT);
    void CheckTimeZone();

    std::function<void()> wake_;
    std::function<void(Change)> systemChanged_;
    HWND hwnd_ = nullptr;
    HANDLE fine_ = nullptr;   // high resolution, for frame-rate updates
    HANDLE coarse_ = nullptr; // coalescable, for once-a-second updates and deadlines
    HANDLE alarm_ = nullptr;
    PTP_WAIT fineWait_ = nullptr;
    PTP_WAIT coarseWait_ = nullptr;
    PTP_WAIT alarmWait_ = nullptr;
    std::optional<WallTime> alarmAt_;
    bool alarmResume_ = false;
    bool awake_ = false;
    std::wstring zoneKey_;
};

} // namespace clepsy
