#pragma once

#include <guiddef.h>

// How Windows and Clepsy's own files tell this Clepsy apart from other apps.
//
// With the environment variable CLEPSY_TEST_PROFILE set, all of it changes, so a copy being
// tested runs beside the user's Clepsy without touching its timers, notifications or
// registration.
namespace clepsy::identity {

[[nodiscard]] bool IsTestProfile();

// The AppUserModelID: groups Clepsy's windows, notifications and media session.
// installer/Clepsy.iss has the same ID and class.
[[nodiscard]] wchar_t const* Aumid();
// The COM class Windows calls when a notification or one of its buttons is clicked.
[[nodiscard]] GUID const& ActivatorClsid();
[[nodiscard]] wchar_t const* ActivatorClsidText();

// What Windows calls it.
[[nodiscard]] wchar_t const* DisplayName();
// The folder in %LOCALAPPDATA% that holds the saved state.
[[nodiscard]] wchar_t const* DataFolder();
// The AppInstance key of the one running Clepsy.
[[nodiscard]] wchar_t const* InstanceKey();

} // namespace clepsy::identity
