# Clepsy

A small native Windows app for **alarms, countdowns and stopwatches**: as many as you like, all at once. It also works with **your media keys and the Windows media flyout**. The timer you're watching appears as "now playing", Play/Pause on your keyboard or headset starts, pauses or dismisses it, and alarms can pause your music while they ring. A **Now playing** page shows and controls what other apps are playing (Spotify, browser tabs, …), with a sleep timer that can stop at the end of the track.

Written in C++20 with WinUI 3 (Windows App SDK, C++/WinRT). See [docs/PLAN.md](docs/PLAN.md) for the design and roadmap.

> Status: **M2 in progress.** The UI follows the WinUI 3 design: Overview, Timers, Alarms, Stopwatch, Now playing, Settings, plus compact-overlay windows. State is saved to `%LOCALAPPDATA%\Clepsy\state.json`. Alarms ring only while Clepsy is open; Windows notifications are planned (M4).

## Prerequisites

| Tool | Install |
|---|---|
| Visual Studio 2026 Build Tools with the C++ workload (MSVC v145, Windows SDK 10.0.26100) and the **WinUI application development** C++ tools | `winget install Microsoft.VisualStudio.BuildTools --override "--quiet --wait --add Microsoft.VisualStudio.Workload.VCTools --add Microsoft.VisualStudio.ComponentGroup.WindowsAppDevelopment.VC.BuildTools --includeRecommended"` |
| CMake ≥ 3.28 | `winget install Kitware.CMake` |
| Ninja | `winget install Ninja-build.Ninja` |
| Git | `winget install Git.Git` |

NuGet packages (Windows App SDK, C++/WinRT, SDK build tools) are restored into `packages\` by the build script; no NuGet CLI is needed.

## Build

```powershell
.\scripts\build.ps1                       # engine tests (CMake) + app (MSBuild), Debug
.\scripts\build.ps1 -Preset release -Run  # Release build, then launch
```

If PowerShell refuses to run scripts, run `Set-ExecutionPolicy -Scope CurrentUser RemoteSigned` once, or call `powershell -ExecutionPolicy Bypass -File .\scripts\build.ps1`.

The app is at `build\app\x64\<Configuration>\Clepsy.exe`. It is unpackaged and self-contained: copy the whole folder to run it elsewhere, no runtime install needed.

By hand, from a developer shell (`. .\scripts\dev-shell.ps1`):

```powershell
cmake --preset debug; cmake --build --preset debug; ctest --preset debug
msbuild Clepsy.sln -t:restore -p:RestorePackagesConfig=true -p:Platform=x64
msbuild Clepsy.sln -m -p:Configuration=Debug -p:Platform=x64
```

`Clepsy.sln` also opens in Visual Studio.

## Layout

| Path | What |
|---|---|
| `src/core/` | Timer engine (countdowns, alarms, stopwatches), no Windows dependencies, unit-tested in `tests/` |
| `src/app/*.xaml` | Pages, windows and the two card controls; runtime classes in `Views.idl` |
| `src/app/ViewModels/` | `AppState` (the clock, alerts, saving) and per-item view models |
| `src/app/Controls/` | `Glyph` (design icons), `ArcRing`, x:Bind helpers |
| `src/app/Services/` | Storage, dialogs, alarm sounds, formatting, Clepsy's own media-flyout session |
