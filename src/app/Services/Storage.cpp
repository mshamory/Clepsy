#include "pch.h"
#include "Storage.h"

#include "Identity.h"

#include <shlobj_core.h>

#include <fstream>
#include <sstream>

using namespace winrt::Windows::Data::Json;

namespace clepsy::storage {

namespace {

std::wstring Folder() {
    PWSTR path = nullptr;
    std::wstring folder;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_LocalAppData, KF_FLAG_CREATE, nullptr, &path))) {
        folder = std::wstring(path) + L"\\" + identity::DataFolder();
        CoTaskMemFree(path);
        CreateDirectoryW(folder.c_str(), nullptr);
    }
    return folder;
}

std::wstring FilePath() { return Folder() + L"\\state.json"; }

// JSON numbers are doubles; values here stay well inside 2^53.
JsonValue Num(std::int64_t v) { return JsonValue::CreateNumberValue(static_cast<double>(v)); }
JsonValue Str(std::wstring const& v) { return JsonValue::CreateStringValue(v); }
JsonValue Bool(bool v) { return JsonValue::CreateBooleanValue(v); }

std::int64_t GetInt(JsonObject const& o, wchar_t const* key, std::int64_t fallback = 0) {
    return o.HasKey(key) && o.GetNamedValue(key).ValueType() == JsonValueType::Number
               ? static_cast<std::int64_t>(o.GetNamedNumber(key))
               : fallback;
}
std::optional<std::int64_t> GetOptInt(JsonObject const& o, wchar_t const* key) {
    if (!o.HasKey(key) || o.GetNamedValue(key).ValueType() != JsonValueType::Number) return std::nullopt;
    return static_cast<std::int64_t>(o.GetNamedNumber(key));
}
std::wstring GetStr(JsonObject const& o, wchar_t const* key, std::wstring const& fallback = L"") {
    return o.HasKey(key) && o.GetNamedValue(key).ValueType() == JsonValueType::String
               ? std::wstring(o.GetNamedString(key))
               : fallback;
}
bool GetBool(JsonObject const& o, wchar_t const* key, bool fallback) {
    return o.HasKey(key) && o.GetNamedValue(key).ValueType() == JsonValueType::Boolean ? o.GetNamedBoolean(key)
                                                                                         : fallback;
}
JsonArray GetArray(JsonObject const& o, wchar_t const* key) {
    return o.HasKey(key) && o.GetNamedValue(key).ValueType() == JsonValueType::Array ? o.GetNamedArray(key)
                                                                                       : JsonArray{};
}

} // namespace

std::optional<StateDto> Load() {
    std::ifstream in(FilePath(), std::ios::binary);
    if (!in) return std::nullopt;
    std::stringstream buffer;
    buffer << in.rdbuf();
    in.close();
    std::string text = buffer.str();
    // Editors (and PowerShell's Set-Content -Encoding utf8) may add a UTF-8 byte-order mark.
    if (text.starts_with("\xEF\xBB\xBF")) text.erase(0, 3);
    JsonObject root{nullptr};
    if (!JsonObject::TryParse(winrt::to_hstring(text), root)) {
        // Unreadable: keep it beside the new state instead of overwriting it on the next save.
        SYSTEMTIME t{};
        GetLocalTime(&t);
        const std::wstring aside = std::format(L"{}\\state.unreadable-{:04}{:02}{:02}-{:02}{:02}{:02}.json", Folder(), t.wYear,
                                               t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond);
        MoveFileExW(FilePath().c_str(), aside.c_str(), MOVEFILE_REPLACE_EXISTING);
        return std::nullopt;
    }

    StateDto s;
    s.savedAt = GetInt(root, L"savedAt");
    for (auto const& v : GetArray(root, L"timers")) {
        if (v.ValueType() != JsonValueType::Object) continue;
        auto o = v.GetObject();
        s.timers.push_back({GetStr(o, L"name", L"Timer"), GetInt(o, L"durationMs"), GetOptInt(o, L"stretchedMs"),
                            GetStr(o, L"state", L"ready"), GetInt(o, L"elapsedMs"), GetOptInt(o, L"doneAt")});
    }
    for (auto const& v : GetArray(root, L"alarms")) {
        if (v.ValueType() != JsonValueType::Object) continue;
        auto o = v.GetObject();
        AlarmDto a;
        a.label = GetStr(o, L"label");
        a.hour = static_cast<int>(GetInt(o, L"hour", 7));
        a.minute = static_cast<int>(GetInt(o, L"minute"));
        a.days = static_cast<int>(GetInt(o, L"days"));
        a.enabled = GetBool(o, L"enabled", false);
        a.sound = GetStr(o, L"sound", L"Alarm");
        a.snoozeMinutes = static_cast<int>(GetInt(o, L"snoozeMinutes", 10));
        a.nextFire = GetOptInt(o, L"nextFire");
        a.snoozed = GetBool(o, L"snoozed", false);
        s.alarms.push_back(std::move(a));
    }
    for (auto const& v : GetArray(root, L"stopwatches")) {
        if (v.ValueType() != JsonValueType::Object) continue;
        auto o = v.GetObject();
        StopwatchDto w;
        w.name = GetStr(o, L"name", L"Stopwatch");
        w.elapsedMs = GetInt(o, L"elapsedMs");
        w.running = GetBool(o, L"running", false);
        for (auto const& lap : GetArray(o, L"lapsMs"))
            if (lap.ValueType() == JsonValueType::Number) w.lapsMs.push_back(static_cast<std::int64_t>(lap.GetNumber()));
        w.firstStartedAt = GetOptInt(o, L"firstStartedAt");
        s.stopwatches.push_back(std::move(w));
    }
    if (root.HasKey(L"settings") && root.GetNamedValue(L"settings").ValueType() == JsonValueType::Object) {
        auto o = root.GetNamedObject(L"settings");
        s.settings.theme = GetStr(o, L"theme", L"System");
        s.settings.pauseMediaOnTimerEnd = GetBool(o, L"pauseMediaOnTimerEnd", true);
        s.settings.pauseMediaDuringAlarm = GetBool(o, L"pauseMediaDuringAlarm", true);
        s.settings.stopwatchFollowsPlayback = GetBool(o, L"stopwatchFollowsPlayback", false);
        s.settings.defaultSound = GetStr(o, L"defaultSound", L"Alarm");
        s.settings.defaultSnoozeMinutes = static_cast<int>(GetInt(o, L"defaultSnoozeMinutes", 10));
        s.settings.closeToTray = GetBool(o, L"closeToTray", true);
        s.settings.wakeForAlarms = GetBool(o, L"wakeForAlarms", false);
        s.settings.alarmsInDoNotDisturb = GetBool(o, L"alarmsInDoNotDisturb", false);
    }
    return s;
}

void Save(StateDto const& s) {
    JsonObject root;
    root.SetNamedValue(L"version", Num(1));
    root.SetNamedValue(L"savedAt", Num(s.savedAt));

    JsonArray timers;
    for (auto const& t : s.timers) {
        JsonObject o;
        o.SetNamedValue(L"name", Str(t.name));
        o.SetNamedValue(L"durationMs", Num(t.durationMs));
        if (t.stretchedMs) o.SetNamedValue(L"stretchedMs", Num(*t.stretchedMs));
        o.SetNamedValue(L"state", Str(t.state));
        o.SetNamedValue(L"elapsedMs", Num(t.elapsedMs));
        if (t.doneAt) o.SetNamedValue(L"doneAt", Num(*t.doneAt));
        timers.Append(o);
    }
    root.SetNamedValue(L"timers", timers);

    JsonArray alarms;
    for (auto const& a : s.alarms) {
        JsonObject o;
        o.SetNamedValue(L"label", Str(a.label));
        o.SetNamedValue(L"hour", Num(a.hour));
        o.SetNamedValue(L"minute", Num(a.minute));
        o.SetNamedValue(L"days", Num(a.days));
        o.SetNamedValue(L"enabled", Bool(a.enabled));
        o.SetNamedValue(L"sound", Str(a.sound));
        o.SetNamedValue(L"snoozeMinutes", Num(a.snoozeMinutes));
        if (a.nextFire) o.SetNamedValue(L"nextFire", Num(*a.nextFire));
        if (a.snoozed) o.SetNamedValue(L"snoozed", Bool(true));
        alarms.Append(o);
    }
    root.SetNamedValue(L"alarms", alarms);

    JsonArray stopwatches;
    for (auto const& w : s.stopwatches) {
        JsonObject o;
        o.SetNamedValue(L"name", Str(w.name));
        o.SetNamedValue(L"elapsedMs", Num(w.elapsedMs));
        o.SetNamedValue(L"running", Bool(w.running));
        JsonArray laps;
        for (auto lap : w.lapsMs) laps.Append(Num(lap));
        o.SetNamedValue(L"lapsMs", laps);
        if (w.firstStartedAt) o.SetNamedValue(L"firstStartedAt", Num(*w.firstStartedAt));
        stopwatches.Append(o);
    }
    root.SetNamedValue(L"stopwatches", stopwatches);

    JsonObject settings;
    settings.SetNamedValue(L"theme", Str(s.settings.theme));
    settings.SetNamedValue(L"pauseMediaOnTimerEnd", Bool(s.settings.pauseMediaOnTimerEnd));
    settings.SetNamedValue(L"pauseMediaDuringAlarm", Bool(s.settings.pauseMediaDuringAlarm));
    settings.SetNamedValue(L"stopwatchFollowsPlayback", Bool(s.settings.stopwatchFollowsPlayback));
    settings.SetNamedValue(L"defaultSound", Str(s.settings.defaultSound));
    settings.SetNamedValue(L"defaultSnoozeMinutes", Num(s.settings.defaultSnoozeMinutes));
    settings.SetNamedValue(L"closeToTray", Bool(s.settings.closeToTray));
    settings.SetNamedValue(L"wakeForAlarms", Bool(s.settings.wakeForAlarms));
    settings.SetNamedValue(L"alarmsInDoNotDisturb", Bool(s.settings.alarmsInDoNotDisturb));
    root.SetNamedValue(L"settings", settings);

    const std::string utf8 = winrt::to_string(root.Stringify());
    const std::wstring path = FilePath();
    const std::wstring temp = path + L".tmp";
    {
        std::ofstream out(temp, std::ios::binary | std::ios::trunc);
        if (!out) return;
        out.write(utf8.data(), static_cast<std::streamsize>(utf8.size()));
        if (!out) return;
    }
    if (!MoveFileExW(temp.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
        DeleteFileW(temp.c_str());
}

} // namespace clepsy::storage
