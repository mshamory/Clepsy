#include "pch.h"
#include "Fmt.h"

namespace clepsy::fmt {

using namespace std::chrono;

namespace {

struct Parts {
    long long h, m, s, cs; // hours, minutes, seconds, centiseconds
};

Parts Split(Duration d) {
    if (d < Duration{0}) d = -d;
    const long long ms = d.count();
    return {ms / 3'600'000, ms / 60'000 % 60, ms / 1000 % 60, ms % 1000 / 10};
}

} // namespace

std::wstring Countdown(Duration remaining, bool withHours) {
    const long long total = remaining <= Duration{0} ? 0 : (remaining.count() + 999) / 1000;
    const long long h = total / 3600, m = total / 60 % 60, s = total % 60;
    return withHours || h > 0 ? std::format(L"{}:{:02}:{:02}", h, m, s) : std::format(L"{:02}:{:02}", m, s);
}

std::wstring Length(Duration d) { return Countdown(d, d >= hours{1}); }

std::pair<std::wstring, std::wstring> Stopwatch(Duration t) {
    const Parts p = Split(t);
    std::wstring main = p.h > 0 ? std::format(L"{}:{:02}:{:02}", p.h, p.m, p.s) : std::format(L"{:02}:{:02}", p.m, p.s);
    return {std::move(main), std::format(L".{:02}", p.cs)};
}

std::wstring Lap(Duration t) {
    const Parts p = Split(t);
    return p.h > 0 ? std::format(L"{}:{:02}:{:02}.{:02}", p.h, p.m, p.s, p.cs)
                   : std::format(L"{}:{:02}.{:02}", p.m, p.s, p.cs);
}

std::wstring LapDelta(Duration d) {
    const wchar_t* sign = d < Duration{0} ? L"\u2212" : L"+";
    const Parts p = Split(d);
    const long long totalMinutes = p.h * 60 + p.m;
    return totalMinutes >= 1 ? std::format(L"{}{}:{:02}.{:02}", sign, totalMinutes, p.s, p.cs)
                             : std::format(L"{}{}.{:02}", sign, p.s, p.cs);
}

std::wstring MediaTime(Duration t) {
    const Parts p = Split(t < Duration{0} ? Duration{0} : t);
    return p.h > 0 ? std::format(L"{}:{:02}:{:02}", p.h, p.m, p.s) : std::format(L"{}:{:02}", p.m, p.s);
}

std::wstring Span(Duration d) {
    if (d < minutes{1}) return L"less than a minute";
    if (d >= days{2}) return std::format(L"{} days", duration_cast<days>(d).count());
    const long long mins = (d.count() + 59'999) / 60'000;
    const long long h = mins / 60, m = mins % 60;
    if (h == 0) return std::format(L"{} min", m);
    if (m == 0) return std::format(L"{} hr", h);
    return std::format(L"{} hr {} min", h, m);
}

std::wstring Ago(Duration d) {
    if (d >= hours{1}) return Span(d);
    const Parts p = Split(d);
    return std::format(L"{}:{:02}", p.m, p.s);
}

namespace {

std::wstring LocaleString(LCTYPE type) {
    wchar_t buf[128]{};
    const int n = GetLocaleInfoEx(LOCALE_NAME_USER_DEFAULT, type, buf, 128);
    return n > 0 ? std::wstring(buf) : std::wstring();
}

} // namespace

bool Uses24Hour() { return LocaleString(LOCALE_SSHORTTIME).find(L'H') != std::wstring::npos; }

std::pair<std::wstring, std::wstring> Clock(int hour, int minute) {
    if (Uses24Hour()) return {std::format(L"{}:{:02}", hour, minute), L""};
    const int h12 = hour % 12 == 0 ? 12 : hour % 12;
    std::wstring period = LocaleString(hour < 12 ? LOCALE_S1159 : LOCALE_S2359);
    if (period.empty()) period = hour < 12 ? L"AM" : L"PM";
    return {std::format(L"{}:{:02}", h12, minute), period};
}

std::wstring ClockText(int hour, int minute) {
    auto [time, period] = Clock(hour, minute);
    return period.empty() ? time : time + L" " + period;
}

std::pair<int, int> LocalHourMinute(WallTime t) {
    const auto local = current_zone()->to_local(t);
    const hh_mm_ss tod{local - floor<days>(local)};
    return {static_cast<int>(tod.hours().count()), static_cast<int>(tod.minutes().count())};
}

std::wstring LongDate() {
    wchar_t buf[128]{};
    const int n = GetDateFormatEx(LOCALE_NAME_USER_DEFAULT, 0, nullptr, L"dddd, MMMM d", buf, 128, nullptr);
    return n > 0 ? std::wstring(buf) : std::wstring();
}

} // namespace clepsy::fmt
