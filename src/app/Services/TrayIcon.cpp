#include "pch.h"
#include "TrayIcon.h"

#include <shellapi.h>
#include <windowsx.h>

namespace clepsy {

namespace {

constexpr UINT kCallback = WM_APP + 1;
constexpr UINT kIconId = 1;
constexpr wchar_t kClassName[] = L"Clepsy.TrayIcon";

HICON LoadSmallIcon(UINT dpi) {
    // Icon resource 1 (Clepsy.rc), at the notification area's size for this DPI.
    const int size = GetSystemMetricsForDpi(SM_CXSMICON, dpi);
    return static_cast<HICON>(LoadImageW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(1), IMAGE_ICON, size, size, 0));
}

} // namespace

TrayIcon::TrayIcon() {
    const HINSTANCE instance = GetModuleHandleW(nullptr);
    WNDCLASSEXW wc{sizeof(wc)};
    wc.lpfnWndProc = WndProc;
    wc.hInstance = instance;
    wc.lpszClassName = kClassName;
    RegisterClassExW(&wc); // fails harmlessly if already registered

    // A hidden top-level window rather than a message-only one: only top-level
    // windows receive the TaskbarCreated broadcast sent when Explorer restarts.
    hwnd_ = CreateWindowExW(0, kClassName, L"Clepsy tray", WS_OVERLAPPED, 0, 0, 0, 0, nullptr, nullptr, instance, this);
    taskbarCreated_ = RegisterWindowMessageW(L"TaskbarCreated");
    icon_ = LoadSmallIcon(GetDpiForSystem());
    Add();
}

TrayIcon::~TrayIcon() {
    if (hwnd_) {
        NOTIFYICONDATAW nid{sizeof(nid)};
        nid.hWnd = hwnd_;
        nid.uID = kIconId;
        Shell_NotifyIconW(NIM_DELETE, &nid);
        DestroyWindow(hwnd_);
    }
    if (icon_) DestroyIcon(icon_);
}

void TrayIcon::Add() {
    NOTIFYICONDATAW nid{sizeof(nid)};
    nid.hWnd = hwnd_;
    nid.uID = kIconId;
    nid.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP | NIF_SHOWTIP;
    nid.uCallbackMessage = kCallback;
    nid.hIcon = icon_;
    wcsncpy_s(nid.szTip, tooltip_.c_str(), _TRUNCATE);
    Shell_NotifyIconW(NIM_ADD, &nid);
    nid.uVersion = NOTIFYICON_VERSION_4;
    Shell_NotifyIconW(NIM_SETVERSION, &nid);
}

void TrayIcon::SetTooltip(std::wstring const& text) {
    if (text == tooltip_) return;
    tooltip_ = text;
    NOTIFYICONDATAW nid{sizeof(nid)};
    nid.hWnd = hwnd_;
    nid.uID = kIconId;
    nid.uFlags = NIF_TIP | NIF_SHOWTIP;
    wcsncpy_s(nid.szTip, tooltip_.c_str(), _TRUNCATE);
    Shell_NotifyIconW(NIM_MODIFY, &nid);
}

void TrayIcon::ShowMenu(POINT at) {
    if (!BuildMenu) return;
    auto items = BuildMenu();
    HMENU menu = CreatePopupMenu();
    for (size_t i = 0; i < items.size(); ++i) {
        auto const& item = items[i];
        if (item.text.empty()) {
            AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
            continue;
        }
        const UINT flags = MF_STRING | (item.action ? 0 : MF_GRAYED);
        AppendMenuW(menu, flags, i + 1, item.text.c_str());
        if (item.isDefault) SetMenuDefaultItem(menu, static_cast<UINT>(i + 1), FALSE);
    }
    // The documented dance so the menu closes when the user clicks elsewhere.
    SetForegroundWindow(hwnd_);
    const UINT flags = TPM_RETURNCMD | TPM_NONOTIFY | TPM_RIGHTBUTTON |
                       (GetSystemMetrics(SM_MENUDROPALIGNMENT) ? TPM_RIGHTALIGN : TPM_LEFTALIGN) | TPM_BOTTOMALIGN;
    const UINT chosen = static_cast<UINT>(TrackPopupMenuEx(menu, flags, at.x, at.y, hwnd_, nullptr));
    PostMessageW(hwnd_, WM_NULL, 0, 0);
    DestroyMenu(menu);
    if (chosen > 0 && chosen <= items.size() && items[chosen - 1].action) items[chosen - 1].action();
}

LRESULT CALLBACK TrayIcon::WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    if (msg == WM_NCCREATE) {
        auto* cs = reinterpret_cast<CREATESTRUCTW*>(lParam);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(cs->lpCreateParams));
    }
    auto* self = reinterpret_cast<TrayIcon*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    if (self) {
        if (msg == kCallback) {
            switch (LOWORD(lParam)) {
            case NIN_SELECT:
            case NIN_KEYSELECT:
                if (self->Activated) self->Activated();
                return 0;
            case WM_CONTEXTMENU: self->ShowMenu({GET_X_LPARAM(wParam), GET_Y_LPARAM(wParam)}); return 0;
            case WM_MOUSEMOVE:
                if (self->Hovered) self->Hovered();
                return 0;
            }
            return 0;
        }
        if (msg == self->taskbarCreated_ && self->taskbarCreated_ != 0) {
            self->Add();
            return 0;
        }
        if (msg == WM_DPICHANGED || msg == WM_SETTINGCHANGE) {
            if (HICON icon = LoadSmallIcon(GetDpiForSystem())) {
                if (self->icon_) DestroyIcon(self->icon_);
                self->icon_ = icon;
                NOTIFYICONDATAW nid{sizeof(nid)};
                nid.hWnd = hwnd;
                nid.uID = kIconId;
                nid.uFlags = NIF_ICON;
                nid.hIcon = icon;
                Shell_NotifyIconW(NIM_MODIFY, &nid);
            }
        }
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

} // namespace clepsy
