#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

// What Clepsy saves, and its JSON text (UTF-8). Touches no files: see Storage.h.
// Times are milliseconds; instants are Unix seconds.
namespace clepsy::storage {

struct TimerDto {
    std::wstring name;
    std::int64_t durationMs = 0;
    std::optional<std::int64_t> stretchedMs; // this run's length, if +1 min or a snooze changed it
    std::wstring state; // ready | running | paused | done
    std::int64_t elapsedMs = 0;
    std::optional<std::int64_t> doneAt;
};

struct AlarmDto {
    std::wstring label;
    int hour = 7, minute = 0;
    int days = 0; // Monday-first mask
    bool enabled = false;
    std::wstring sound;
    int snoozeMinutes = 10;
    std::optional<std::int64_t> nextFire; // when it is due
    bool snoozed = false;                 // nextFire is the end of a snooze
};

struct StopwatchDto {
    std::wstring name;
    std::int64_t elapsedMs = 0;
    bool running = false;
    std::vector<std::int64_t> lapsMs;
    std::optional<std::int64_t> firstStartedAt;
};

struct SettingsDto {
    std::wstring theme = L"System";
    bool pauseMediaOnTimerEnd = true;
    bool pauseMediaDuringAlarm = true;
    bool stopwatchFollowsPlayback = false;
    std::wstring defaultSound = L"Alarm";
    int defaultSnoozeMinutes = 10;
    bool closeToTray = true;
    bool wakeForAlarms = false;
    bool alarmsInDoNotDisturb = false;
    bool timersInDoNotDisturb = false;
};

struct StateDto {
    std::int64_t savedAt = 0;
    std::vector<TimerDto> timers;
    std::vector<AlarmDto> alarms;
    std::vector<StopwatchDto> stopwatches;
    SettingsDto settings;
};

// Nothing when the text isn't a JSON object. Missing fields get their defaults.
std::optional<StateDto> FromJson(std::string text);
std::string ToJson(StateDto const& state);

} // namespace clepsy::storage
