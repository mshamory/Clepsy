#include "pch.h"
#include "TimerVm.h"
#if __has_include("TimerVm.g.cpp")
#include "TimerVm.g.cpp"
#endif

#include "AppState.h"
#include "Services/Fmt.h"

using namespace std::chrono_literals;

namespace winrt::Clepsy::implementation {

namespace {

Clepsy::TimerStatus StatusOf(clepsy::TimerState s) {
    switch (s) {
    case clepsy::TimerState::Running: return TimerStatus::Running;
    case clepsy::TimerState::Paused: return TimerStatus::Paused;
    case clepsy::TimerState::Ringing: return TimerStatus::Done;
    default: return TimerStatus::Ready;
    }
}

} // namespace

TimerVm::TimerVm(clepsy::TimerId id) : id_(id) { Refresh(clepsy::Instant::now()); }

clepsy::Duration TimerVm::Remaining(clepsy::Instant now) const {
    const auto& engine = clepsy::ui::State().Engine();
    const clepsy::Timer* t = engine.find(id_);
    return t ? engine.displayValue(*t, now) : clepsy::Duration{0};
}

void TimerVm::Toggle() {
    if (IsRunning()) {
        clepsy::ui::State().Engine().pause(id_, clepsy::Instant::now());
        Changed();
    } else {
        Start();
    }
}

void TimerVm::Start() {
    auto& engine = clepsy::ui::State().Engine();
    const auto now = clepsy::Instant::now();
    if (IsDone()) engine.reset(id_); // starting a finished timer starts it over
    engine.start(id_, now);
    doneAt_.reset();
    clepsy::ui::State().ClearAlertFor(id_);
    Changed();
}

void TimerVm::Reset() {
    clepsy::ui::State().Engine().reset(id_);
    doneAt_.reset();
    clepsy::ui::State().ClearAlertFor(id_);
    Changed();
}

void TimerVm::AddMinute() {
    const bool wasDone = IsDone();
    clepsy::ui::State().Engine().addTime(id_, 1min, clepsy::Instant::now());
    if (wasDone) {
        doneAt_.reset();
        clepsy::ui::State().ClearAlertFor(id_);
    }
    Changed();
}

void TimerVm::Snooze(int minutes) {
    clepsy::ui::State().Engine().addTime(id_, std::chrono::minutes{minutes}, clepsy::Instant::now());
    doneAt_.reset();
    clepsy::ui::State().ClearAlertFor(id_);
    Changed();
}

void TimerVm::Update(std::wstring const& name, clepsy::Duration duration) {
    auto& engine = clepsy::ui::State().Engine();
    clepsy::Timer* t = engine.find(id_);
    if (!t) return;
    t->label = name;
    if (duration != t->duration) {
        t->duration = duration;
        Reset(); // a new length starts over, as in the design
        return;
    }
    Changed();
}

void TimerVm::Refresh(clepsy::Instant now) {
    const auto& engine = clepsy::ui::State().Engine();
    const clepsy::Timer* t = engine.find(id_);
    if (!t) return;

    Set(name_, hstring{t->label}, L"Name");
    if (Set(state_, StatusOf(t->state), L"State")) {
        Raise(L"IsRunning");
        Raise(L"IsDone");
    }

    const clepsy::Duration remaining = engine.displayValue(*t, now);
    const clepsy::Duration length = t->runLength();
    const bool withHours = length >= 1h;
    Set(remainingText_, hstring{clepsy::fmt::Countdown(remaining, withHours)}, L"RemainingText");
    Set(fontSize_, withHours ? 24.0 : 28.0, L"RemainingFontSize");

    double progress = 0;
    if (state_ == TimerStatus::Done) progress = 1;
    else if (state_ != TimerStatus::Ready && length.count() > 0)
        progress = static_cast<double>(remaining.count()) / static_cast<double>(length.count());
    Set(progress_, progress, L"Progress");

    std::wstring detail;
    switch (state_) {
    case TimerStatus::Running: detail = L"of " + clepsy::fmt::Length(length); break;
    case TimerStatus::Paused: detail = L"Paused"; break;
    case TimerStatus::Done:
        detail = doneAt_ ? L"Ended " + clepsy::fmt::Ago(now.wall - *doneAt_) + L" ago" : L"Done";
        break;
    default: detail = L"Ready"; break;
    }
    Set(detailText_, hstring{detail}, L"DetailText");
}

void TimerVm::Changed() {
    Refresh(clepsy::Instant::now());
    clepsy::ui::State().OnItemChanged();
}

} // namespace winrt::Clepsy::implementation
