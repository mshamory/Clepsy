#pragma once

#include "LapVm.g.h"
#include "StopwatchVm.g.h"
#include "Observable.h"
#include "core/TimerEngine.h"

namespace winrt::Clepsy::implementation {

struct LapVm : LapVmT<LapVm>, clepsy::ui::Observable<LapVm> {
    LapVm(int number, clepsy::Duration lapTime, clepsy::Duration overall, std::optional<clepsy::Duration> delta);

    Clepsy::LapKind Kind() const { return kind_; }
    void Kind(Clepsy::LapKind kind);
    hstring NumberText() const;
    hstring LapText() const { return lapText_; }
    hstring OverallText() const { return overallText_; }
    hstring DeltaText() const { return deltaText_; }
    clepsy::Duration LapTime() const { return lapTime_; }

private:
    int number_;
    clepsy::Duration lapTime_;
    Clepsy::LapKind kind_ = LapKind::Normal;
    hstring lapText_, overallText_, deltaText_;
};

// A stopwatch in the engine, with its laps newest-first as in the design.
struct StopwatchVm : StopwatchVmT<StopwatchVm>, clepsy::ui::Observable<StopwatchVm> {
    explicit StopwatchVm(clepsy::TimerId id);

    hstring Name() const { return name_; }
    bool IsRunning() const { return running_; }
    bool IsSelected() const { return selected_; }
    hstring MainText() const { return mainText_; }
    hstring FractionText() const { return fractionText_; }
    hstring FullText() const { return mainText_ + fractionText_; }
    hstring CurrentLapText() const { return currentLapText_; }
    hstring SummaryText() const { return summaryText_; }
    hstring StatusText() const { return statusText_; }
    Windows::Foundation::Collections::IObservableVector<Clepsy::LapVm> Laps() const { return laps_; }

    void Toggle();
    void Lap();
    void Reset();

    // App-side API.
    clepsy::TimerId Id() const { return id_; }
    void Start();
    void Pause();
    void Rename(std::wstring const& name);
    void SetSelected(bool selected) { Set(selected_, selected, L"IsSelected"); }
    std::optional<clepsy::WallTime> FirstStartedAt() const { return firstStartedAt_; }
    void SetFirstStartedAt(std::optional<clepsy::WallTime> at) { firstStartedAt_ = at; }
    void RebuildLaps();
    void Refresh(clepsy::Instant now);

private:
    void UpdateSummary();
    void Changed();

    clepsy::TimerId id_;
    std::optional<clepsy::WallTime> firstStartedAt_;
    Windows::Foundation::Collections::IObservableVector<Clepsy::LapVm> laps_;
    hstring name_;
    bool running_ = false;
    bool selected_ = false;
    hstring mainText_{L"00:00"}, fractionText_{L".00"}, currentLapText_, summaryText_, statusText_{L"Ready"};
};

} // namespace winrt::Clepsy::implementation
