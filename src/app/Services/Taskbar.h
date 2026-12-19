#pragma once

#include <winrt/base.h>

#include <shobjidl_core.h>

namespace clepsy {

// The progress bar on a window's taskbar button (ITaskbarList3), set only when it changes.
class TaskbarProgress {
public:
    enum class State { None, Normal, Paused, Error };

    void Attach(HWND hwnd) { hwnd_ = hwnd; }
    // fraction is 0..1; ignored for State::None.
    void Show(State state, double fraction);

private:
    bool Ensure();

    HWND hwnd_ = nullptr;
    winrt::com_ptr<ITaskbarList3> list_;
    bool failed_ = false;
    State state_ = State::None;
    int permille_ = -1;
};

} // namespace clepsy
