#pragma once

#include "TimerVm.g.h"
#include "Observable.h"
#include "core/TimerEngine.h"

namespace winrt::Clepsy::implementation {

// A countdown in the engine, as the Timers page and timer cards show it.
struct TimerVm : TimerVmT<TimerVm>, clepsy::ui::Observable<TimerVm> {
    explicit TimerVm(clepsy::TimerId id);

    hstring Name() const { return name_; }
    Clepsy::TimerStatus State() const { return state_; }
    bool IsRunning() const { return state_ == TimerStatus::Running; }
    bool IsDone() const { return state_ == TimerStatus::Done; }
    hstring RemainingText() const { return remainingText_; }
    hstring DetailText() const { return detailText_; }
    double Progress() const { return progress_; }
    double RemainingFontSize() const { return fontSize_; }

    void Toggle();
    void Reset();
    void AddMinute();

    // App-side: ring again in `minutes` (a done timer restarts with that much left).
    void Snooze(int minutes);

    // App-side API (not projected).
    clepsy::TimerId Id() const { return id_; }
    void Start();
    void Update(std::wstring const& name, clepsy::Duration duration);
    void MarkDone(clepsy::WallTime at) { doneAt_ = at; }
    std::optional<clepsy::WallTime> DoneAt() const { return doneAt_; }
    void SetDoneAt(std::optional<clepsy::WallTime> at) { doneAt_ = at; }
    clepsy::Duration Remaining(clepsy::Instant now) const;
    void Refresh(clepsy::Instant now);

private:
    void Changed();

    clepsy::TimerId id_;
    std::optional<clepsy::WallTime> doneAt_;
    hstring name_;
    Clepsy::TimerStatus state_ = TimerStatus::Ready;
    hstring remainingText_;
    hstring detailText_;
    double progress_ = 0;
    double fontSize_ = 28;
};

} // namespace winrt::Clepsy::implementation
