#pragma once

#include "Timer.h"

namespace clepsy {

// Whether Windows' Do Not Disturb (Focus assist) is on. Unknown where Windows
// doesn't tell: Windows 10, earlier Windows 11, or later, once Clepsy has quit.
enum class DoNotDisturb : std::uint8_t { Unknown, Off, On };

// How something that goes off gets the user's attention.
struct RingStyle {
    bool sound = true;    // Clepsy plays the sound (and pauses media, flashes, keeps the PC on)
    bool popup = true;    // the notification pops up, rather than going straight to the notification center
    bool insistent = true; // notification scenario "alarm", which Windows lets through Do Not Disturb,
                           // or "reminder", which it lets through only if the user allows reminders
    bool operator==(const RingStyle&) const = default;
};

// `breakThrough`: the user lets this kind of item ring in Do Not Disturb. (Timers
// have no such setting yet: they always sound, with a "reminder".) When unsure,
// ring: a disturbance is better than an alarm silently missed.
[[nodiscard]] constexpr RingStyle ring_style(TimerKind kind, bool breakThrough, DoNotDisturb dnd) {
    if (kind != TimerKind::Alarm) return {.sound = true, .popup = true, .insistent = false};
    if (breakThrough || dnd == DoNotDisturb::Off) return {};
    if (dnd == DoNotDisturb::On) return {.sound = false, .popup = false, .insistent = false};
    return {.sound = true, .popup = true, .insistent = false};
}

} // namespace clepsy
