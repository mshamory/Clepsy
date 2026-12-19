#include "pch.h"
#include "Ui.h"
#if __has_include("Ui.g.cpp")
#include "Ui.g.cpp"
#endif

using winrt::Microsoft::UI::Xaml::Application;
using winrt::Microsoft::UI::Xaml::Style;

namespace winrt::Clepsy::implementation {

Style Ui::Get(wchar_t const* key) {
    return Application::Current().Resources().Lookup(box_value(key)).as<Style>();
}

Style Ui::RingStyle(Clepsy::TimerStatus state) {
    switch (state) {
    case TimerStatus::Done: return Get(L"RingDoneStyle");
    case TimerStatus::Paused: return Get(L"RingPausedStyle");
    default: return Get(L"RingAccentStyle");
    }
}

Style Ui::ReadoutStyle(Clepsy::TimerStatus state) {
    return Get(state == TimerStatus::Done ? L"ReadoutDoneTextStyle" : L"ReadoutTextStyle");
}

Style Ui::CardStyle(bool attention) { return Get(attention ? L"CardBorderAttentionStyle" : L"CardBorderStyle"); }

Style Ui::SelectableCardStyle(bool selected) {
    return Get(selected ? L"CardBorderSelectedStyle" : L"CardBorderStyle");
}

Style Ui::LapStyle(Clepsy::LapKind kind) {
    switch (kind) {
    case LapKind::Best: return Get(L"LapBestTextStyle");
    case LapKind::Worst: return Get(L"LapWorstTextStyle");
    default: return Get(L"LapTextStyle");
    }
}

Style Ui::ToggleIconStyle(bool active) {
    return Get(active ? L"SubtleIconButtonActiveStyle" : L"SubtleIconButtonStyle");
}

Style Ui::RepeatStyle(Windows::Media::MediaPlaybackAutoRepeatMode mode) {
    return ToggleIconStyle(mode != Windows::Media::MediaPlaybackAutoRepeatMode::None);
}

Style Ui::PresetStyle(int32_t selected, int32_t value) {
    return Get(selected == value ? L"PresetButtonSelectedStyle" : L"PresetButtonStyle");
}

} // namespace winrt::Clepsy::implementation
