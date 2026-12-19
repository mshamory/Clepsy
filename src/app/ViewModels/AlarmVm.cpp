#include "pch.h"
#include "AlarmVm.h"
#if __has_include("AlarmVm.g.cpp")
#include "AlarmVm.g.cpp"
#endif

#include "AppState.h"
#include "Services/Fmt.h"
#include "Services/Sounds.h"

namespace winrt::Clepsy::implementation {

namespace {
constexpr const wchar_t* kDayNames[] = {L"Mon", L"Tue", L"Wed", L"Thu", L"Fri", L"Sat", L"Sun"};
constexpr const wchar_t* kDayProps[] = {L"Mon", L"Tue", L"Wed", L"Thu", L"Fri", L"Sat", L"Sun"};
} // namespace

std::uint8_t AlarmVm::ToEngineDays(int mondayFirst) {
    std::uint8_t out = 0;
    for (int i = 0; i < 7; ++i)
        if (mondayFirst & (1 << i)) out |= static_cast<std::uint8_t>(1u << ((i + 1) % 7));
    return out;
}

int AlarmVm::FromEngineDays(std::uint8_t sundayFirst) {
    int out = 0;
    for (int i = 0; i < 7; ++i)
        if (sundayFirst & (1u << ((i + 1) % 7))) out |= 1 << i;
    return out;
}

AlarmVm::AlarmVm(clepsy::TimerId id, std::wstring sound) : id_(id), sound_(std::move(sound)) {
    Refresh(clepsy::Instant::now());
}

int AlarmVm::Hour() const {
    const auto* t = clepsy::ui::State().Engine().find(id_);
    return t ? t->alarm.hour : 0;
}
int AlarmVm::Minute() const {
    const auto* t = clepsy::ui::State().Engine().find(id_);
    return t ? t->alarm.minute : 0;
}
int AlarmVm::Days() const { return days_; }
int AlarmVm::SnoozeMinutes() const {
    const auto* t = clepsy::ui::State().Engine().find(id_);
    return t ? static_cast<int>(t->alarm.snooze.count()) : 10;
}
std::optional<clepsy::WallTime> AlarmVm::NextAt() const {
    const auto* t = clepsy::ui::State().Engine().find(id_);
    if (!t || t->state != clepsy::TimerState::Running) return std::nullopt;
    return t->nextFire;
}
bool AlarmVm::IsRinging() const {
    const auto* t = clepsy::ui::State().Engine().find(id_);
    return t && t->state == clepsy::TimerState::Ringing;
}

void AlarmVm::Enabled(bool value) {
    if (value == enabled_) return;
    auto& engine = clepsy::ui::State().Engine();
    const auto now = clepsy::Instant::now();
    if (value) {
        engine.start(id_, now);
    } else {
        if (IsRinging()) clepsy::ui::State().DismissAlarm(id_);
        engine.pause(id_, now); // disarm
    }
    Changed();
}

Windows::Foundation::IReference<bool> AlarmVm::HasDay(int index) const { return (days_ & (1 << index)) != 0; }

void AlarmVm::SetDay(int index, Windows::Foundation::IReference<bool> const& on) {
    const bool value = on && on.Value();
    SetDays(value ? days_ | (1 << index) : days_ & ~(1 << index));
}

void AlarmVm::SetDays(int days) {
    if (days == days_) return;
    auto& engine = clepsy::ui::State().Engine();
    if (const auto* t = engine.find(id_)) {
        clepsy::AlarmSpec spec = t->alarm;
        spec.weekdays = ToEngineDays(days);
        engine.updateAlarm(id_, spec, clepsy::Instant::now());
    }
    Changed();
}

void AlarmVm::Update(std::wstring const& label, int hour, int minute, int days, std::wstring const& sound, int snooze) {
    auto& engine = clepsy::ui::State().Engine();
    clepsy::Timer* t = engine.find(id_);
    if (!t) return;
    t->label = label;
    sound_ = sound;
    const auto now = clepsy::Instant::now();
    engine.updateAlarm(id_, {.hour = hour, .minute = minute, .weekdays = ToEngineDays(days),
                             .snooze = std::chrono::minutes{snooze}},
                       now);
    // Editing an alarm turns it on, like the Windows Clock app.
    if (t->state == clepsy::TimerState::Idle) engine.start(id_, now);
    Changed();
}

void AlarmVm::Refresh(clepsy::Instant now) {
    const auto& engine = clepsy::ui::State().Engine();
    const clepsy::Timer* t = engine.find(id_);
    if (!t) return;

    if (Set(label_, hstring{t->label}, L"Label")) Raise(L"DisplayLabel");
    Set(enabled_, t->state != clepsy::TimerState::Idle, L"Enabled");

    const int days = FromEngineDays(t->alarm.weekdays);
    if (days != days_) {
        days_ = days;
        for (auto* p : kDayProps) Raise(p);
    }

    auto [time, period] = clepsy::fmt::Clock(t->alarm.hour, t->alarm.minute);
    Set(timeText_, hstring{time}, L"TimeText");
    Set(periodText_, hstring{period}, L"PeriodText");

    std::wstring daysText;
    switch (days_) {
    case 0: daysText = L"Once"; break;
    case 0b1111111: daysText = L"Every day"; break;
    case 0b0011111: daysText = L"Weekdays"; break;
    case 0b1100000: daysText = L"Weekends"; break;
    default:
        for (int i = 0; i < 7; ++i)
            if (days_ & (1 << i)) daysText += (daysText.empty() ? L"" : L", ") + std::wstring(kDayNames[i]);
    }

    const std::wstring sound = clepsy::sounds::Name(sound_);
    std::wstring detail;
    if (t->state == clepsy::TimerState::Ringing) {
        detail = std::format(L"Ringing  \u00b7  {}  \u00b7  {}", daysText, sound);
    } else if (t->state == clepsy::TimerState::Running && t->nextFire) {
        detail = std::format(L"Rings in {}  \u00b7  {}  \u00b7  {}  \u00b7  Snooze {} min",
                             clepsy::fmt::Span(*t->nextFire - now.wall), daysText, sound, t->alarm.snooze.count());
    } else {
        detail = std::format(L"Off  \u00b7  {}  \u00b7  {}", daysText, sound);
    }
    Set(detailText_, hstring{detail}, L"DetailText");
}

void AlarmVm::Changed() {
    Refresh(clepsy::Instant::now());
    clepsy::ui::State().OnItemChanged();
}

} // namespace winrt::Clepsy::implementation
