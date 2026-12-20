#pragma once

#include <functional>
#include <string>
#include <vector>

namespace clepsy {

// Clepsy's icon in the notification area: a tooltip, a left click that opens the
// app, and a context menu built when it opens. Owns a hidden window for the
// shell's callbacks, and puts the icon back if Explorer restarts.
class TrayIcon {
public:
    struct MenuItem {
        std::wstring text;               // empty: a separator
        std::function<void()> action;    // null: disabled
        bool isDefault = false;          // drawn bold; what a left click does
    };

    TrayIcon();
    ~TrayIcon();
    TrayIcon(TrayIcon const&) = delete;
    TrayIcon& operator=(TrayIcon const&) = delete;

    void SetTooltip(std::wstring const& text);

    std::function<void()> Activated;
    // The pointer moved over the icon: a chance to refresh the tooltip before it shows.
    std::function<void()> Hovered;
    std::function<std::vector<MenuItem>()> BuildMenu;

private:
    static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);
    void Add();
    void ShowMenu(POINT at);

    HWND hwnd_ = nullptr;
    HICON icon_ = nullptr;
    UINT taskbarCreated_ = 0;
    std::wstring tooltip_ = L"Clepsy";
};

} // namespace clepsy
