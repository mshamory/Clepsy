#include "Wave.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace clepsy {

namespace {

// WAV files are little-endian, like every PC Clepsy runs on.
template <typename T>
T read(std::span<const std::uint8_t> data, std::size_t at) {
    T value{};
    std::memcpy(&value, data.data() + at, sizeof(T));
    return value;
}

bool tag(std::span<const std::uint8_t> data, std::size_t at, const char* name) {
    return std::memcmp(data.data() + at, name, 4) == 0;
}

} // namespace

std::optional<Wave> parse_wave(std::span<const std::uint8_t> file) {
    if (file.size() < 12 || !tag(file, 0, "RIFF") || !tag(file, 8, "WAVE")) return std::nullopt;
    Wave wave;
    std::size_t at = 12;
    while (file.size() - at >= 8) {
        const std::size_t body = at + 8;
        const std::size_t declared = read<std::uint32_t>(file, at + 4);
        const std::size_t size = std::min(declared, file.size() - body); // tolerate a cut-off last chunk
        if (tag(file, at, "fmt ")) {
            if (size < 16) return std::nullopt;
            if (read<std::uint16_t>(file, body) != 1 || read<std::uint16_t>(file, body + 14) != 16) return std::nullopt;
            wave.channels = read<std::uint16_t>(file, body + 2);
            wave.sampleRate = read<std::uint32_t>(file, body + 4);
        } else if (tag(file, at, "data")) {
            if (wave.channels == 0 || wave.sampleRate == 0) return std::nullopt; // "fmt " comes first
            const std::size_t count = size / 2 / wave.channels * wave.channels;  // whole frames only
            if (count == 0) return std::nullopt;
            wave.samples.resize(count);
            std::memcpy(wave.samples.data(), file.data() + body, count * 2);
            return wave;
        }
        const std::size_t next = size + (size & 1); // chunks are padded to even sizes
        if (next >= file.size() - body) break;
        at = body + next;
    }
    return std::nullopt;
}

std::vector<std::int16_t> fade_in(const Wave& wave, Duration length, double from) {
    const std::size_t frames = wave.frames();
    if (frames == 0 || length <= Duration{0}) return {};
    const std::size_t fade =
        std::max<std::size_t>(1, static_cast<std::size_t>(length.count()) * wave.sampleRate / 1000);
    const std::size_t total = (fade + frames - 1) / frames * frames;
    std::vector<std::int16_t> out;
    out.reserve(total * wave.channels);
    for (std::size_t f = 0; f < total; ++f) {
        // Squared: loudness is perceived roughly logarithmically, so a straight line sounds sudden.
        const double x = std::min(1.0, static_cast<double>(f) / static_cast<double>(fade));
        const double gain = from + (1.0 - from) * x * x;
        for (std::size_t c = 0; c < wave.channels; ++c)
            out.push_back(static_cast<std::int16_t>(std::lround(wave.samples[f % frames * wave.channels + c] * gain)));
    }
    return out;
}

} // namespace clepsy
