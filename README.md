# Clepsy

A small native Windows 10 and 11 app for **alarms, countdowns and stopwatches**: as many as you like, all at once. It also works with **your media keys and the Windows media flyout**. The timer you're watching appears as "now playing", Play/Pause on your keyboard or headset starts, pauses or dismisses it, and alarms can pause your music while they ring. A **Now playing** page shows and controls what other apps are playing (Spotify, browser tabs, …), with a sleep timer that can stop at the end of the track.

Written in C++20 with WinUI 3 (Windows App SDK, C++/WinRT). See [docs/PLAN.md](docs/PLAN.md) for the design and roadmap.

> Status: **M4 done.** The UI follows the WinUI 3 design: Overview, Timers, Alarms, Stopwatch, Now playing, Settings, plus compact-overlay windows. Clepsy keeps running in the notification area when you close its window, and its taskbar button shows the current countdown. It wakes only when something is due, so it costs no CPU while hidden, and an alarm can wake the PC from sleep (Settings › Background). State is saved to `%LOCALAPPDATA%\Clepsy\state.json`. A Windows notification lets you snooze or dismiss what rings (or give a timer one more minute), and alarms start quietly and get louder. Alarms and timers stay silent in Do Not Disturb unless you let them ring, with a switch for each (Settings › Notifications). After you quit Clepsy, Windows rings running timers and the next two weeks of alarms for it.

## Install

Each [release](https://github.com/mshamory/clepsy/releases) has two downloads for 64-bit Windows:

- **`Clepsy-<version>-x64-setup.exe`** installs Clepsy for you only, in `%LOCALAPPDATA%\Programs\Clepsy`, without admin rights. Run a newer one to update: it quits the installed Clepsy first if it is running, which saves its state. `/VERYSILENT` installs without any windows, and doesn't start Clepsy afterwards.
- **`Clepsy-<version>-x64.zip`** is the portable version: unzip it anywhere and run `Clepsy.exe`. If the Start menu has no working Clepsy shortcut, it adds one for this copy: Windows takes the app's name in the media flyout from there and would otherwise say "Unknown app". If you delete the portable copy, delete that shortcut too.

Both keep your timers, alarms and settings in `%LOCALAPPDATA%\Clepsy`. Uninstalling asks whether to delete them, and a silent uninstall keeps them; either way nothing rings any more. The downloads aren't signed yet, so Windows SmartScreen may warn about them.

`Clepsy.exe --quit` makes the Clepsy running from that same folder save, hand its alarms and countdowns to Windows (like Quit in its notification-area menu) and exit. It returns once that process is gone, with exit code 0, or 1 if it is still running after 15 seconds.

## Prerequisites

| Tool | Install |
|---|---|
| Visual Studio 2026 (or 2022) Build Tools with the C++ workload (MSVC, Windows SDK 10.0.26100) and the **WinUI application development** C++ tools | `winget install Microsoft.VisualStudio.BuildTools --override "--quiet --wait --add Microsoft.VisualStudio.Workload.VCTools --add Microsoft.VisualStudio.ComponentGroup.WindowsAppDevelopment.VC.BuildTools --includeRecommended"` |
| Git | `winget install Git.Git` |
| Inno Setup 6.7, only for `-Package` | `winget install --id JRSoftware.InnoSetup --scope user` |

Everything builds with MSBuild from `Clepsy.sln`: the app and the engine's unit tests (`tests/CoreTests.vcxproj`). NuGet packages (the Windows App SDK components Clepsy uses, C++/WinRT, WebView2, SDK build tools) are restored into `packages\` by the build script; no NuGet CLI is needed.

## Build

```powershell
.\scripts\build.ps1                               # Debug build + unit tests
.\scripts\build.ps1 -Configuration Release -Run   # Release build, then launch
.\scripts\build.ps1 -Configuration Release -Version 1.2.3 -Package
```

`-Package` writes `build\dist\Clepsy-<version>-x64-setup.exe` (the installer, from `installer\Clepsy.iss`), `…-x64.zip` (the app) and `…-symbols.zip` (the `.pdb`). `-SkipTests` skips the unit tests.

Quit a Clepsy that runs from the folder you are building first (its notification-area icon › Quit). When the NuGet packages change, such as after an upgrade of the Windows App SDK, the next build starts over by itself.

To try a build without touching your own timers, set `CLEPSY_TEST_PROFILE` to `1` before starting it. That copy is called "Clepsy Test", keeps its state in `%LOCALAPPDATA%\Clepsy Test` and has its own notifications and Start menu shortcut, so it can run beside your Clepsy if it is in another folder.

If PowerShell refuses to run scripts, run `Set-ExecutionPolicy -Scope CurrentUser RemoteSigned` once, or call `powershell -ExecutionPolicy Bypass -File .\scripts\build.ps1`.

The app is at `build\app\x64\<Configuration>\Clepsy.exe` and the tests at `build\tests\x64\<Configuration>\clepsy_core_tests.exe`. The app is unpackaged and self-contained: copy the whole folder (or unzip the package) to run it elsewhere, no runtime install needed.

By hand, from a developer shell (`. .\scripts\dev-shell.ps1`):

```powershell
msbuild Clepsy.sln -t:restore -p:RestorePackagesConfig=true -p:Platform=x64
msbuild Clepsy.sln -m -p:Configuration=Debug -p:Platform=x64
```

`Clepsy.sln` also opens in Visual Studio.

## Versions and releases

The version lives in `Directory.Build.props` (`ClepsyVersion`, `MAJOR.MINOR.PATCH`). It is stamped into `Clepsy.exe`'s file properties and shown on the Settings page; `-Version` (or `msbuild -p:ClepsyVersion=…`) overrides it.

GitHub Actions:
- **CI** (`.github/workflows/ci.yml`): every push to `main` and every pull request builds Debug and Release and runs the unit tests. The Release installer and zips are attached to the run as an artifact.
- **Release** (`.github/workflows/release.yml`): pushing a tag `vX.Y.Z` builds that version, runs the tests and publishes a GitHub release with the installer, the app and symbols zips and generated notes. The winget manifest for it is attached to the workflow run.

```powershell
git tag v0.2.0; git push origin v0.2.0
```

To offer a release through winget, download its installer and write the manifest, with the hash of that exact file:

```powershell
gh release download v0.2.0 --pattern *-setup.exe --dir build\dist
.\scripts\winget-manifest.ps1 -Version 0.2.0
winget validate build\dist\winget\manifests\m\MikeShamory\Clepsy\0.2.0
```

Then submit that folder to [microsoft/winget-pkgs](https://github.com/microsoft/winget-pkgs) as a pull request.

## Layout

| Path | What |
|---|---|
| `src/core/` | Timer engine (countdowns, alarms, stopwatches), no Windows dependencies, unit-tested in `tests/` |
| `src/app/*.xaml` | Pages, windows and the two card controls; runtime classes in `Views.idl` |
| `src/app/ViewModels/` | `AppState` (the clock, alerts, saving) and per-item view models |
| `src/app/Controls/` | `Glyph` (Segoe Fluent Icons by name), `ArcRing`, x:Bind helpers |
| `src/app/Services/` | Storage, dialogs, alarm sounds, formatting, Clepsy's own media-flyout session |
| `installer/` | Inno Setup script for the installer |

## License

Clepsy's own code is under the [MIT license](LICENSE).

The installer and the zip also include Microsoft components (the Windows App SDK runtime and WebView2), which the MIT license doesn't cover. By installing or using Clepsy you accept their license terms, which are in its `licenses` folder, along with the notices for them and for C++/WinRT.
