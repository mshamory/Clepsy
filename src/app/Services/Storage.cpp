#include "pch.h"
#include "Storage.h"

#include "Identity.h"

#include <shlobj_core.h>

#include <fstream>
#include <sstream>

namespace clepsy::storage {

namespace {

std::wstring Folder() {
    PWSTR path = nullptr;
    std::wstring folder;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_LocalAppData, KF_FLAG_CREATE, nullptr, &path))) {
        folder = std::wstring(path) + L"\\" + identity::DataFolder();
        CoTaskMemFree(path);
        CreateDirectoryW(folder.c_str(), nullptr);
    }
    return folder;
}

std::wstring FilePath() { return Folder() + L"\\state.json"; }

} // namespace

std::optional<StateDto> Load() {
    std::ifstream in(FilePath(), std::ios::binary);
    if (!in) return std::nullopt;
    std::stringstream buffer;
    buffer << in.rdbuf();
    in.close();
    auto state = FromJson(buffer.str());
    if (!state) {
        // Unreadable: keep it beside the new state instead of overwriting it on the next save.
        SYSTEMTIME t{};
        GetLocalTime(&t);
        const std::wstring aside = std::format(L"{}\\state.unreadable-{:04}{:02}{:02}-{:02}{:02}{:02}.json", Folder(), t.wYear,
                                               t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond);
        MoveFileExW(FilePath().c_str(), aside.c_str(), MOVEFILE_REPLACE_EXISTING);
    }
    return state;
}

void Save(StateDto const& s) {
    const std::string utf8 = ToJson(s);
    const std::wstring path = FilePath();
    const std::wstring temp = path + L".tmp";
    {
        std::ofstream out(temp, std::ios::binary | std::ios::trunc);
        if (!out) return;
        out.write(utf8.data(), static_cast<std::streamsize>(utf8.size()));
        if (!out) return;
    }
    if (!MoveFileExW(temp.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
        DeleteFileW(temp.c_str());
}

} // namespace clepsy::storage
