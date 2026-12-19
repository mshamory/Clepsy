#include "Format.h"

#include <format>

namespace clepsy {

std::wstring format_duration(Duration d, bool tenths) {
    using namespace std::chrono;
    if (d < Duration{0}) d = Duration{0};
    // Countdowns round up so "00:00" only shows once time is truly up;
    // callers wanting floor behaviour (stopwatches) pass tenths=true.
    const auto total = tenths ? floor<milliseconds>(d) : ceil<seconds>(d);
    const auto h = duration_cast<hours>(total);
    const auto m = duration_cast<minutes>(total - h);
    const auto s = duration_cast<seconds>(total - h - m);

    std::wstring out = h.count() > 0
                           ? std::format(L"{}:{:02}:{:02}", h.count(), m.count(), s.count())
                           : std::format(L"{:02}:{:02}", m.count(), s.count());
    if (tenths) {
        const auto ms = duration_cast<milliseconds>(total - h - m - s).count();
        out += std::format(L".{}", ms / 100);
    }
    return out;
}

} // namespace clepsy
