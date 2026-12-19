#pragma once

#include <string_view>

namespace clepsy::icons {

// A fresh geometry for one of the design's icons ("Play", "Timer", ...), or null.
winrt::Microsoft::UI::Xaml::Media::Geometry Geometry(std::wstring_view name);
winrt::Microsoft::UI::Xaml::Controls::PathIcon PathIcon(std::wstring_view name);

} // namespace clepsy::icons
