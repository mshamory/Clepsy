#include "pch.h"
#include "StopwatchVm.h"
#if __has_include("LapVm.g.cpp")
#include "LapVm.g.cpp"
#endif
#if __has_include("StopwatchVm.g.cpp")
#include "StopwatchVm.g.cpp"
#endif

#include "AppState.h"
#include "Services/Fmt.h"

namespace winrt::Clepsy::implementation {

// ── LapVm ──────────────────────────────────────────────────────────────────

LapVm::LapVm(int number, clepsy::Duration lapTime, clepsy::Duration overall, std::optional<clepsy::Duration> delta)
    : number_(number), lapTime_(lapTime), lapText_(clepsy::fmt::Lap(lapTime)),
      overallText_(clepsy::fmt::Lap(overall)), deltaText_(delta ? clepsy::fmt::LapDelta(*delta) : L"\u2014") {}

void LapVm::Kind(Clepsy::LapKind kind) {
    if (Set(kind_, kind, L"Kind")) Raise(L"NumberText");
}

hstring LapVm::NumberText() const {
    switch (kind_) {
    case LapKind::Best: return hstring{std::format(L"Lap {}  \u00b7  Best", number_)};
    case LapKind::Worst: return hstring{std::format(L"Lap {}  \u00b7  Slowest", number_)};
    default: return hstring{std::format(L"Lap {}", number_)};
    }
}

// ── StopwatchVm ────────────────────────────────────────────────────────────

StopwatchVm::StopwatchVm(clepsy::TimerId id)
    : id_(id), laps_(single_threaded_observable_vector<Clepsy::LapVm>()) {
    RebuildLaps();
    UpdateSummary();
    Refresh(clepsy::Instant::now());
}

void StopwatchVm::Toggle() {
    if (running_) Pause();
    else Start();
}

void StopwatchVm::Start() {
    if (running_) return;
    const auto now = clepsy::Instant::now();
    clepsy::ui::State().Engine().start(id_, now);
    if (!firstStartedAt_) firstStartedAt_ = now.wall;
    Changed();
}

void StopwatchVm::Pause() {
    if (!running_) return;
    clepsy::ui::State().Engine().pause(id_, clepsy::Instant::now());
    Changed();
}

void StopwatchVm::Reset() {
    auto& engine = clepsy::ui::State().Engine();
    const auto now = clepsy::Instant::now();
    const bool wasRunning = running_;
    engine.reset(id_);
    firstStartedAt_.reset();
    if (wasRunning) { // keeps running from zero, as in the design
        engine.start(id_, now);
        firstStartedAt_ = now.wall;
    }
    RebuildLaps();
    Changed();
}

void StopwatchVm::Lap() {
    auto& engine = clepsy::ui::State().Engine();
    const size_t before = engine.find(id_) ? engine.find(id_)->laps.size() : 0;
    engine.lap(id_, clepsy::Instant::now());
    if (engine.find(id_) && engine.find(id_)->laps.size() != before) {
        RebuildLaps();
        Changed();
    }
}

void StopwatchVm::Rename(std::wstring const& name) {
    if (clepsy::Timer* t = clepsy::ui::State().Engine().find(id_)) t->label = name;
    Changed();
}

void StopwatchVm::RebuildLaps() {
    const clepsy::Timer* t = clepsy::ui::State().Engine().find(id_);
    laps_.Clear();
    if (!t) return;
    const auto& marks = t->laps;
    std::vector<Clepsy::LapVm> rows; // oldest first while building
    for (size_t i = 0; i < marks.size(); ++i) {
        const clepsy::Duration lapTime = marks[i] - (i > 0 ? marks[i - 1] : clepsy::Duration{0});
        std::optional<clepsy::Duration> delta;
        if (i > 0) delta = lapTime - (marks[i - 1] - (i > 1 ? marks[i - 2] : clepsy::Duration{0}));
        rows.push_back(make<LapVm>(static_cast<int>(i + 1), lapTime, marks[i], delta));
    }
    // Best and slowest only mean something once there are three laps to compare.
    if (rows.size() >= 3) {
        auto lapTimeOf = [](Clepsy::LapVm const& l) { return get_self<LapVm>(l)->LapTime(); };
        auto [mn, mx] = std::minmax_element(rows.begin(), rows.end(),
                                            [&](auto const& a, auto const& b) { return lapTimeOf(a) < lapTimeOf(b); });
        get_self<LapVm>(*mn)->Kind(LapKind::Best);
        get_self<LapVm>(*mx)->Kind(LapKind::Worst);
    }
    for (auto it = rows.rbegin(); it != rows.rend(); ++it) laps_.Append(*it);
}

void StopwatchVm::UpdateSummary() {
    const clepsy::Timer* t = clepsy::ui::State().Engine().find(id_);
    const size_t n = t ? t->laps.size() : 0;
    std::wstring laps = n == 0 ? L"No laps" : n == 1 ? L"1 lap" : std::format(L"{} laps", n);
    if (firstStartedAt_) {
        auto [h, m] = clepsy::fmt::LocalHourMinute(*firstStartedAt_);
        laps += L"  \u00b7  started " + clepsy::fmt::ClockText(h, m);
    }
    Set(summaryText_, hstring{laps}, L"SummaryText");
}

void StopwatchVm::Refresh(clepsy::Instant now) {
    const clepsy::Timer* t = clepsy::ui::State().Engine().find(id_);
    if (!t) return;
    Set(name_, hstring{t->label}, L"Name");
    Set(running_, t->state == clepsy::TimerState::Running, L"IsRunning");

    const clepsy::Duration elapsed = t->clock.elapsed(now.steady);
    auto [main, fraction] = clepsy::fmt::Stopwatch(elapsed);
    const bool a = Set(mainText_, hstring{main}, L"MainText");
    const bool b = Set(fractionText_, hstring{fraction}, L"FractionText");
    if (a || b) Raise(L"FullText");

    const clepsy::Duration lastMark = t->laps.empty() ? clepsy::Duration{0} : t->laps.back();
    Set(currentLapText_,
        hstring{std::format(L"Lap {}  \u00b7  {}", t->laps.size() + 1, clepsy::fmt::Lap(elapsed - lastMark))},
        L"CurrentLapText");
    Set(statusText_, hstring{running_ ? L"Running" : elapsed.count() == 0 ? L"Ready" : L"Paused"}, L"StatusText");
}

void StopwatchVm::Changed() {
    UpdateSummary();
    Refresh(clepsy::Instant::now());
    clepsy::ui::State().OnItemChanged();
}

} // namespace winrt::Clepsy::implementation
