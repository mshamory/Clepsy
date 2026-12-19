#pragma once

#include <string>
#include <string_view>
#include <vector>

// Alarm sounds. The design's toasts used Windows' looping alarm sounds; until
// notifications land (PLAN M4) Clepsy plays the same sounds itself from
// %WINDIR%\Media while something rings.
namespace clepsy::sounds {

struct Sound {
    std::wstring key;  // "Alarm", "Alarm2" ... "Alarm10"
    std::wstring name; // "Alarm 1" ...
};

inline constexpr std::wstring_view Default = L"Alarm";

const std::vector<Sound>& All();
std::wstring Name(std::wstring_view key);
int IndexOf(std::wstring_view key);

// Start (or switch to) a looping alarm sound; Stop silences it.
void PlayLooping(std::wstring_view key);
void Stop();

} // namespace clepsy::sounds
