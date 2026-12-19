#pragma once

#include "core/Instant.h"

#include <string>
#include <utility>

// Text formatting shared by the view models (ported from the design's Fmt.cs).
namespace clepsy::fmt {

using clepsy::Duration;

// Countdown readout; rounds up so a timer shows 00:01 until it actually ends.
std::wstring Countdown(Duration remaining, bool withHours);
// A duration such as 10:00 or 1:30:00.
std::wstring Length(Duration d);
// Stopwatch readout split into "24:07" and ".38".
std::pair<std::wstring, std::wstring> Stopwatch(Duration t);
// Lap times such as 3:41.70 or 1:02:44.10.
std::wstring Lap(Duration t);
std::wstring LapDelta(Duration d);
// Media positions such as 1:42 or 1:02:09.
std::wstring MediaTime(Duration t);
// "8 hr 49 min", "12 min", "less than a minute", "2 days".
std::wstring Span(Duration d);
// "0:42" style elapsed time for "Ended 0:42 ago".
std::wstring Ago(Duration d);

bool Uses24Hour();
// Clock time split into "6:30" and "AM" (period is empty on 24-hour clocks).
std::pair<std::wstring, std::wstring> Clock(int hour, int minute);
std::wstring ClockText(int hour, int minute);
// Local hour/minute of a wall-clock instant.
std::pair<int, int> LocalHourMinute(WallTime t);
// "Thursday, December 17" in the user's locale.
std::wstring LongDate();

} // namespace clepsy::fmt
