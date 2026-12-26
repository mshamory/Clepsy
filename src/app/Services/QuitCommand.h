#pragma once

// `Clepsy.exe --quit`: ask the running Clepsy to save and exit, for installers and scripts.
namespace clepsy::quit_command {

// The AppInstance key of the one running Clepsy (main.cpp registers it).
constexpr wchar_t kInstanceKey[] = L"Clepsy.Main";

// Whether a command line contains the --quit argument.
bool IsIn(std::wstring const& commandLine);

// Quits the running Clepsy, if any, and waits until its process is gone. Returns the exit
// code for this process: 0 when nothing is running any more, 1 if Clepsy didn't exit in time.
int Run();

} // namespace clepsy::quit_command
