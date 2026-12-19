#include "pch.h"
#include "Icons.h"

// Clepsy's icon names mapped to Segoe Fluent Icons, the system icon font
// (https://learn.microsoft.com/windows/apps/design/style/segoe-fluent-icons-font).
// The font has no timer, alarm-clock or picture-in-picture glyph; the closest
// official ones stand in (a clock with a back arrow, the ringer bell, open in new window).
namespace clepsy::icons {

namespace {

struct Entry {
    std::wstring_view name;
    std::wstring_view glyph;
};

constexpr Entry kIcons[] = {
    {L"Add", L"\xE710"},            // Add
    {L"Alarm", L"\xEA8F"},          // Ringer
    {L"CompactOverlay", L"\xE8A7"}, // OpenInNewWindow
    {L"Delete", L"\xE74D"},         // Delete
    {L"Edit", L"\xE70F"},           // Edit
    {L"Expand", L"\xE944"},         // ReturnToWindow
    {L"Flag", L"\xE7C1"},           // Flag
    {L"More", L"\xE712"},           // More
    {L"Music", L"\xE8D6"},          // Audio
    {L"Next", L"\xE893"},           // Next
    {L"Overview", L"\xE8A9"},       // ViewAll
    {L"Pause", L"\xE769"},          // Pause
    {L"Play", L"\xE768"},           // Play
    {L"Previous", L"\xE892"},       // Previous
    {L"Repeat", L"\xE8EE"},         // RepeatAll
    {L"Reset", L"\xE72C"},          // Refresh
    {L"Settings", L"\xE713"},       // Settings
    {L"Shuffle", L"\xE8B1"},        // Shuffle
    {L"Stopwatch", L"\xE916"},      // Stopwatch
    {L"Timer", L"\xE81C"},          // clock with a counter-clockwise arrow
    {L"Volume", L"\xE767"},         // Volume
};

} // namespace

std::wstring_view Glyph(std::wstring_view name) {
    for (auto const& e : kIcons)
        if (e.name == name) return e.glyph;
    return {};
}

winrt::Microsoft::UI::Xaml::Media::FontFamily SymbolFont() {
    using namespace winrt::Microsoft::UI::Xaml;
    return Application::Current().Resources().Lookup(winrt::box_value(L"SymbolThemeFontFamily")).as<Media::FontFamily>();
}

winrt::Microsoft::UI::Xaml::Controls::FontIcon FontIcon(std::wstring_view name) {
    winrt::Microsoft::UI::Xaml::Controls::FontIcon icon;
    icon.FontFamily(SymbolFont());
    icon.Glyph(winrt::hstring{Glyph(name)});
    return icon;
}

} // namespace clepsy::icons
