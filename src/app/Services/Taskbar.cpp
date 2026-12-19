#include "pch.h"
#include "Taskbar.h"

#include <algorithm>

namespace clepsy {

bool TaskbarProgress::Ensure() {
    if (list_) return true;
    if (failed_ || !hwnd_) return false;
    list_ = winrt::try_create_instance<ITaskbarList3>(CLSID_TaskbarList, CLSCTX_INPROC_SERVER);
    if (!list_ || FAILED(list_->HrInit())) {
        list_ = nullptr;
        failed_ = true; // no taskbar (e.g. a shell without one): stay quiet
        return false;
    }
    return true;
}

void TaskbarProgress::Show(State state, double fraction) {
    const int permille = state == State::None ? -1 : static_cast<int>(std::clamp(fraction, 0.0, 1.0) * 1000 + 0.5);
    if (state == state_ && permille == permille_) return;
    if (!Ensure()) return;
    TBPFLAG flag = TBPF_NOPROGRESS;
    switch (state) {
    case State::None: flag = TBPF_NOPROGRESS; break;
    case State::Normal: flag = TBPF_NORMAL; break;
    case State::Paused: flag = TBPF_PAUSED; break;
    case State::Error: flag = TBPF_ERROR; break;
    }
    // The value first: setting it turns a "no progress" bar back to normal.
    if (state != State::None) list_->SetProgressValue(hwnd_, static_cast<ULONGLONG>(permille), 1000);
    list_->SetProgressState(hwnd_, flag);
    state_ = state;
    permille_ = permille;
}

} // namespace clepsy
