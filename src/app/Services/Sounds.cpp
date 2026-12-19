#include "pch.h"
#include "Sounds.h"

#include <mmsystem.h>

namespace clepsy::sounds {

const std::vector<Sound>& All() {
    static const std::vector<Sound> all = [] {
        std::vector<Sound> v;
        v.push_back({L"Alarm", L"Alarm 1"});
        for (int i = 2; i <= 10; ++i) v.push_back({std::format(L"Alarm{}", i), std::format(L"Alarm {}", i)});
        return v;
    }();
    return all;
}

int IndexOf(std::wstring_view key) {
    const auto& all = All();
    for (size_t i = 0; i < all.size(); ++i)
        if (all[i].key == key) return static_cast<int>(i);
    return -1;
}

std::wstring Name(std::wstring_view key) {
    const int i = IndexOf(key);
    return i >= 0 ? All()[i].name : All()[0].name;
}

namespace {
std::wstring g_playing;
}

void PlayLooping(std::wstring_view key) {
    int i = IndexOf(key);
    if (i < 0) i = 0;
    if (g_playing == All()[i].key) return;
    wchar_t windir[MAX_PATH]{};
    GetWindowsDirectoryW(windir, MAX_PATH);
    // Alarm01.wav ... Alarm10.wav ship with Windows.
    const std::wstring path = std::format(L"{}\\Media\\Alarm{:02}.wav", windir, i + 1);
    if (PlaySoundW(path.c_str(), nullptr, SND_FILENAME | SND_ASYNC | SND_LOOP | SND_NODEFAULT))
        g_playing = All()[i].key;
    else
        MessageBeep(MB_ICONEXCLAMATION);
}

void Stop() {
    if (g_playing.empty()) return;
    PlaySoundW(nullptr, nullptr, 0);
    g_playing.clear();
}

} // namespace clepsy::sounds
