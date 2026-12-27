#pragma once

#include "Timer.h"

#include <optional>
#include <span>

namespace clepsy {

// Whether Windows' Do Not Disturb (Focus assist) is on. Unknown where Windows
// doesn't tell: Windows 10, earlier Windows 11, or later, once Clepsy has quit.
enum class DoNotDisturb : std::uint8_t { Unknown, Off, On };

// What the user lets ring in Do Not Disturb: one switch each, independent.
struct BreakThrough {
    bool alarms = false;
    bool timers = false;
    [[nodiscard]] constexpr bool allows(TimerKind kind) const { return kind == TimerKind::Alarm ? alarms : timers; }
};

// How something that goes off gets the user's attention.
struct RingStyle {
    bool sound = true;    // Clepsy plays the sound (and pauses media, flashes, keeps the PC on)
    bool popup = true;    // the notification pops up, rather than going straight to the notification center
    bool insistent = true; // notification scenario "alarm", which Windows lets through Do Not Disturb,
                           // or "reminder", which it lets through only if the user allows reminders
    bool operator==(const RingStyle&) const = default;
};

// When unsure, ring: a disturbance is better than an alarm silently missed.
[[nodiscard]] constexpr RingStyle ring_style(TimerKind kind, BreakThrough allowed, DoNotDisturb dnd) {
    if (allowed.allows(kind) || dnd == DoNotDisturb::Off) return {};
    if (dnd == DoNotDisturb::On) return {.sound = false, .popup = false, .insistent = false};
    return {.sound = true, .popup = true, .insistent = false};
}

struct RingingItem {
    TimerId id = 0;
    bool silent = false; // held back by Do Not Disturb
};

// Of several items ringing at once, the one whose sound plays and the one Clepsy shows.
struct RingChoice {
    std::optional<TimerId> heard; // none: all are silent
    std::optional<TimerId> shown;
    bool operator==(const RingChoice&) const = default;
};

// What is heard is what is shown, so that Dismiss stops the sound; a silent item is
// shown only when nothing sounds. `current`, shown so far (0: none), stays if it can.
[[nodiscard]] constexpr RingChoice choose_ringing(std::span<const RingingItem> ringing, TimerId current) {
    RingChoice c;
    std::optional<TimerId> silent;
    for (const RingingItem& r : ringing) {
        auto& pick = r.silent ? silent : c.heard;
        if (!pick || r.id == current) pick = r.id;
    }
    c.shown = c.heard ? c.heard : silent;
    return c;
}

} // namespace clepsy
