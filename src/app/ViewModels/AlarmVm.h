#pragma once

#include "AlarmVm.g.h"
#include "Observable.h"
#include "core/TimerEngine.h"

namespace winrt::Clepsy::implementation {

// An alarm in the engine. Days use the design's Monday-first mask
// (bit 0 = Monday ... bit 6 = Sunday); the engine uses Sunday-first.
struct AlarmVm : AlarmVmT<AlarmVm>, clepsy::ui::Observable<AlarmVm> {
    AlarmVm(clepsy::TimerId id, std::wstring sound);

    hstring Label() const { return label_; }
    hstring DisplayLabel() const { return label_.empty() ? hstring{L"Alarm"} : label_; }
    hstring TimeText() const { return timeText_; }
    hstring PeriodText() const { return periodText_; }
    hstring DetailText() const { return detailText_; }
    bool Enabled() const { return enabled_; }
    void Enabled(bool value);

    Windows::Foundation::IReference<bool> Mon() const { return HasDay(0); }
    void Mon(Windows::Foundation::IReference<bool> const& v) { SetDay(0, v); }
    Windows::Foundation::IReference<bool> Tue() const { return HasDay(1); }
    void Tue(Windows::Foundation::IReference<bool> const& v) { SetDay(1, v); }
    Windows::Foundation::IReference<bool> Wed() const { return HasDay(2); }
    void Wed(Windows::Foundation::IReference<bool> const& v) { SetDay(2, v); }
    Windows::Foundation::IReference<bool> Thu() const { return HasDay(3); }
    void Thu(Windows::Foundation::IReference<bool> const& v) { SetDay(3, v); }
    Windows::Foundation::IReference<bool> Fri() const { return HasDay(4); }
    void Fri(Windows::Foundation::IReference<bool> const& v) { SetDay(4, v); }
    Windows::Foundation::IReference<bool> Sat() const { return HasDay(5); }
    void Sat(Windows::Foundation::IReference<bool> const& v) { SetDay(5, v); }
    Windows::Foundation::IReference<bool> Sun() const { return HasDay(6); }
    void Sun(Windows::Foundation::IReference<bool> const& v) { SetDay(6, v); }

    // App-side API.
    clepsy::TimerId Id() const { return id_; }
    int Hour() const;
    int Minute() const;
    int Days() const;          // Monday-first mask
    int SnoozeMinutes() const;
    std::wstring const& Sound() const { return sound_; }
    std::optional<clepsy::WallTime> NextAt() const;
    bool IsRinging() const;
    void Update(std::wstring const& label, int hour, int minute, int days, std::wstring const& sound, int snooze);
    void Refresh(clepsy::Instant now);

    static std::uint8_t ToEngineDays(int mondayFirst);
    static int FromEngineDays(std::uint8_t sundayFirst);

private:
    Windows::Foundation::IReference<bool> HasDay(int index) const;
    void SetDay(int index, Windows::Foundation::IReference<bool> const& on);
    void SetDays(int days);
    void Changed();

    clepsy::TimerId id_;
    std::wstring sound_;
    hstring label_;
    hstring timeText_;
    hstring periodText_;
    hstring detailText_;
    bool enabled_ = false;
    int days_ = 0;
};

} // namespace winrt::Clepsy::implementation
