#include "pch.h"
#include "Identity.h"

namespace clepsy::identity {

namespace {

constexpr GUID kClsid = {0x8caa5f85, 0x5bb0, 0x4a8d, {0xba, 0xb3, 0x5e, 0x78, 0xc2, 0xc0, 0x9b, 0x26}};
constexpr GUID kTestClsid = {0x5b0d1c3e, 0x7f42, 0x4c19, {0x9a, 0x6d, 0x21, 0xe8, 0x04, 0xb7, 0xf3, 0x5a}};

} // namespace

bool IsTestProfile() {
    static const bool test = GetEnvironmentVariableW(L"CLEPSY_TEST_PROFILE", nullptr, 0) > 1; // set and not empty
    return test;
}

wchar_t const* Aumid() { return IsTestProfile() ? L"Clepsy.Clepsy.Test" : L"Clepsy.Clepsy"; }
GUID const& ActivatorClsid() { return IsTestProfile() ? kTestClsid : kClsid; }
wchar_t const* ActivatorClsidText() {
    return IsTestProfile() ? L"{5B0D1C3E-7F42-4C19-9A6D-21E804B7F35A}" : L"{8CAA5F85-5BB0-4A8D-BAB3-5E78C2C09B26}";
}
wchar_t const* DisplayName() { return IsTestProfile() ? L"Clepsy Test" : L"Clepsy"; }
wchar_t const* DataFolder() { return IsTestProfile() ? L"Clepsy Test" : L"Clepsy"; }
wchar_t const* InstanceKey() { return IsTestProfile() ? L"Clepsy.Test" : L"Clepsy.Main"; }

} // namespace clepsy::identity
