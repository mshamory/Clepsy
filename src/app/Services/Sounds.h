#pragma once

#include <string>
#include <string_view>
#include <vector>

// Alarm sounds: Windows' own looping alarm sounds. Clepsy plays them itself with
// XAudio2, from %WINDIR%\Media, while something rings; the notifications Windows
// shows after Clepsy quits name the same sounds (see EventUri).
namespace clepsy::sounds {

struct Sound {
    std::wstring key;  // "Alarm", "Alarm2" ... "Alarm10"
    std::wstring name; // "Alarm 1" ...
};

inline constexpr std::wstring_view Default = L"Alarm";

const std::vector<Sound>& All();
std::wstring Name(std::wstring_view key);
int IndexOf(std::wstring_view key);

// How a notification names the sound: "ms-winsoundevent:Notification.Looping.Alarm2".
std::wstring EventUri(std::wstring_view key);

// Start (or switch to) a looping alarm sound; Stop silences it. With `gentle` it
// starts quietly and reaches full volume after half a minute. UI thread only.
void PlayLooping(std::wstring_view key, bool gentle);
void Stop();

} // namespace clepsy::sounds
