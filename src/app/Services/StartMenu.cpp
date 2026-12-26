#include "pch.h"
#include "StartMenu.h"

#include "Identity.h"

#include <propkey.h>
#include <propvarutil.h>
#include <shlobj_core.h>
#include <shobjidl_core.h>

namespace clepsy::start_menu {

namespace {

std::wstring ShortcutPath() {
    PWSTR programs = nullptr;
    winrt::check_hresult(SHGetKnownFolderPath(FOLDERID_Programs, KF_FLAG_CREATE, nullptr, &programs));
    std::wstring path = std::format(L"{}\\{}.lnk", programs, identity::DisplayName());
    CoTaskMemFree(programs);
    return path;
}

bool Exists(std::wstring const& path) { return GetFileAttributesW(path.c_str()) != INVALID_FILE_ATTRIBUTES; }

// Whether the shortcut there has Clepsy's ID and starts a program that still exists.
bool Works(std::wstring const& path) {
    if (!Exists(path)) return false;
    auto link = winrt::create_instance<IShellLinkW>(CLSID_ShellLink);
    if (FAILED(link.as<IPersistFile>()->Load(path.c_str(), STGM_READ))) return false;
    wchar_t target[MAX_PATH]{};
    if (link->GetPath(target, MAX_PATH, nullptr, 0) != S_OK || !Exists(target)) return false;
    PROPVARIANT id{};
    if (FAILED(link.as<IPropertyStore>()->GetValue(PKEY_AppUserModel_ID, &id))) return false;
    const bool ours = id.vt == VT_LPWSTR && std::wstring_view{id.pwszVal} == identity::Aumid();
    PropVariantClear(&id);
    return ours;
}

// Whether Windows knows the ID from a shortcut elsewhere in the Start menu (the user may
// have renamed or moved it).
bool Known() {
    winrt::com_ptr<IShellItem> item;
    return SUCCEEDED(SHCreateItemInKnownFolder(FOLDERID_AppsFolder, KF_FLAG_DONT_VERIFY, identity::Aumid(),
                                               IID_PPV_ARGS(item.put())));
}

void Create(std::wstring const& path) {
    wchar_t exe[MAX_PATH]{};
    GetModuleFileNameW(nullptr, exe, MAX_PATH);
    std::wstring folder{exe};
    folder.resize(folder.find_last_of(L'\\'));

    auto link = winrt::create_instance<IShellLinkW>(CLSID_ShellLink);
    winrt::check_hresult(link->SetPath(exe));
    winrt::check_hresult(link->SetWorkingDirectory(folder.c_str()));
    auto store = link.as<IPropertyStore>();
    PROPVARIANT value{};
    winrt::check_hresult(InitPropVariantFromString(identity::Aumid(), &value));
    HRESULT hr = store->SetValue(PKEY_AppUserModel_ID, value);
    PropVariantClear(&value);
    winrt::check_hresult(hr);
    winrt::check_hresult(InitPropVariantFromCLSID(identity::ActivatorClsid(), &value));
    hr = store->SetValue(PKEY_AppUserModel_ToastActivatorCLSID, value);
    PropVariantClear(&value);
    winrt::check_hresult(hr);
    winrt::check_hresult(store->Commit());
    winrt::check_hresult(link.as<IPersistFile>()->Save(path.c_str(), TRUE));
    SHChangeNotify(SHCNE_CREATE, SHCNF_PATHW, path.c_str(), nullptr);
}

} // namespace

void EnsureShortcut() {
    try {
        const std::wstring path = ShortcutPath();
        // A broken one is replaced, wherever Windows thinks the ID leads.
        if (Exists(path) ? Works(path) : Known()) return;
        Create(path);
    } catch (...) {
        // Only the name in the media flyout depends on it.
        OutputDebugStringW(L"Clepsy: could not create the Start menu shortcut\n");
    }
}

} // namespace clepsy::start_menu
