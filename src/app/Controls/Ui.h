#pragma once

#include "Ui.g.h"

namespace winrt::Clepsy::implementation {

struct Ui {
    using Visibility = Microsoft::UI::Xaml::Visibility;
    using Style = Microsoft::UI::Xaml::Style;

    static Visibility Show(bool value) { return value ? Visibility::Visible : Visibility::Collapsed; }
    static Visibility Hide(bool value) { return value ? Visibility::Collapsed : Visibility::Visible; }
    static Visibility ShowIfAny(int32_t count) { return Show(count > 0); }
    static Visibility ShowIfNone(int32_t count) { return Show(count == 0); }
    static Visibility ShowIfSet(Windows::Foundation::IInspectable const& value) { return Show(value != nullptr); }
    static Visibility ShowIfUnset(Windows::Foundation::IInspectable const& value) { return Show(value == nullptr); }
    static Visibility ShowIfText(hstring const& value) { return Show(!value.empty()); }
    static hstring PlayGlyph(bool playing) { return playing ? L"Pause" : L"Play"; }
    static hstring PlayLabel(bool playing) { return playing ? L"Pause" : L"Play"; }
    static double Opacity(bool enabled) { return enabled ? 1.0 : 0.45; }

    static Style RingStyle(Clepsy::TimerStatus state);
    static Style ReadoutStyle(Clepsy::TimerStatus state);
    static Style CardStyle(bool attention);
    static Style SelectableCardStyle(bool selected);
    static Style LapStyle(Clepsy::LapKind kind);
    static Style ToggleIconStyle(bool active);
    static Style RepeatStyle(Windows::Media::MediaPlaybackAutoRepeatMode mode);
    static Style PresetStyle(int32_t selected, int32_t value);

    static Style Get(wchar_t const* key);
};

} // namespace winrt::Clepsy::implementation

namespace winrt::Clepsy::factory_implementation {
struct Ui : UiT<Ui, implementation::Ui> {};
} // namespace winrt::Clepsy::factory_implementation
