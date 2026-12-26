#pragma once

#include "Instant.h"

#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace clepsy {

// 16-bit PCM audio, interleaved by channel.
struct Wave {
    std::uint16_t channels = 0;
    std::uint32_t sampleRate = 0; // frames per second
    std::vector<std::int16_t> samples;

    [[nodiscard]] std::size_t frames() const { return channels ? samples.size() / channels : 0; }
};

// Reads a RIFF/WAVE file's contents. Nothing if it is damaged or not 16-bit PCM.
[[nodiscard]] std::optional<Wave> parse_wave(std::span<const std::uint8_t> file);

// The wave repeated, as many whole times as it takes to cover `length`, with the
// volume rising from `from` (0..1) to full over `length`. Whole repeats, so the
// plain wave can loop right after it without a gap or a jump.
[[nodiscard]] std::vector<std::int16_t> fade_in(const Wave& wave, Duration length, double from);

} // namespace clepsy
