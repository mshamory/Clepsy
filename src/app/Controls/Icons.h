#pragma once

#include <string_view>

namespace clepsy::icons {

// The Segoe Fluent Icons glyph for one of Clepsy's icon names ("Play", "Timer", ...),
// or an empty string for an unknown name.
std::wstring_view Glyph(std::wstring_view name);

// A FontIcon showing that glyph in the system symbol font.
winrt::Microsoft::UI::Xaml::Controls::FontIcon FontIcon(std::wstring_view name);

// The system symbol font (SymbolThemeFontFamily: Segoe Fluent Icons on Windows 11).
winrt::Microsoft::UI::Xaml::Media::FontFamily SymbolFont();

} // namespace clepsy::icons
