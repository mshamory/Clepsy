# Clepsy — Design & Roadmap

> *Clepsydra* (κλεψύδρα): the ancient Greek water clock, which measured fixed intervals for speeches in court. Clepsy measures yours.

Clepsy is a small, fast, native Windows 10 and 11 app for **alarms, countdowns and stopwatches**. You can run as many as you like at once. It plugs into the **system media controls**, so the timer you care about appears in the Windows media flyout, and your keyboard media keys or headset buttons can control it.

## 1. Goals

| Goal | Meaning |
|---|---|
| Native & light | Single static `.exe`. No .NET, Electron or WebView. Starts in under 100 ms and idles at roughly 0% CPU. |
| Many timers | No limit on alarms, countdowns and stopwatches running together. Each has its own label, color and sound. |
| Media-control integration | The focused timer is a "now playing" session. Play/Pause/Next/Prev from keyboards, headsets and the flyout control it. Alarms can pause your music and then resume it. |
| Now-playing awareness | Shows the title, position and duration of media playing in other apps (Spotify, browsers, etc.). Enables track-aware timers such as "stop the music at the end of this song". |
| Reliable alarms | Alarms fire on time even if the app is closed (scheduled toast). They can wake the PC from sleep (waitable timer), and they handle DST and time-zone changes. |
| Keyboard-first | Every action has a shortcut. A global hotkey opens quick-add (`Ctrl+Alt+T`, then type `25m tea`). |

**Non-goals (for v1):** cloud sync, mobile apps, calendar integration, Pomodoro analytics.

## 2. Technology choices

| Concern | Choice | Why |
|---|---|---|
| Language | **C++20** (MSVC 19.5x) | First-class Windows SDK access. C++/WinRT headers ship with the SDK, so no binding layer is needed. |
| Build | **MSBuild + NuGet** (`Clepsy.sln`: the app and the engine tests) | The XAML compiler and C++/WinRT tooling are MSBuild-only, so one build system covers everything. `scripts/build.ps1` restores, builds, tests and packages; GitHub Actions run it for CI and tagged releases. |
| WinRT projection | **C++/WinRT** from Windows SDK 10.0.26100 | `Windows.Media` (SMTC), `Windows.UI.Notifications` (toasts), `Windows.Media.Control` (other apps' sessions). |
| UI | **WinUI 3** (Windows App SDK 2.7, C++/WinRT), unpackaged and self-contained | The design (`migration/`) is WinUI 3 XAML, so pages and styles port almost directly. Fluent controls, Mica, theming, DPI and accessibility come built in. Self-contained deployment means no separate runtime install. Win32 + Direct2D was the M0 approach; it was replaced to match the design. |
| Persistence | JSON in `%LOCALAPPDATA%\Clepsy\timers.json` (via `Windows.Data.Json` to avoid a dependency) | Human-readable, written atomically (write temp file, then `ReplaceFileW`). |
| Audio | **XAudio2** for alarm sounds with gradual volume ramp; for now Windows' own alarm sounds, bundled ones are an open question (§6) | Low latency, mixes with other audio, plays to the default endpoint. |
| Tests | `tests/CoreTests.vcxproj`, a console exe run by `build.ps1` and CI. The hand-rolled runner may move to **Catch2** (NuGet or vendored) in M1 | The engine is pure logic with injected time, so it is fully unit-testable. |
| Packaging | Unpackaged: a per-user **Inno Setup** installer, a portable zip and a **winget** manifest, all from `build.ps1 -Package` and `winget-manifest.ps1`. **MSIX** only if Clepsy goes to the Store | The installer needs no admin rights or certificate, gives a Start menu entry and clean updates, and is a type winget supports. MSIX must be signed to install outside the Store. |

Rust with `windows-rs` was the alternative. It was rejected for v1 because C++/WinRT gives the most direct access to SMTC/interop COM interfaces and has the most samples. The engine is deliberately isolated, so this decision only affects the shell.

## 3. Architecture

```
┌──────────────────────────────── Clepsy.exe ────────────────────────────────┐
│  UI thread (STA)                                                           │
│  ┌──────────────┐  commands   ┌──────────────────┐  events  ┌───────────┐  │
│  │ MainWindow   │────────────▶│   TimerEngine    │─────────▶│ Notifier  │  │
│  │ WinUI 3 XAML │◀────────────│ (src/core, pure) │          │ toast+snd │  │
│  └──────┬───────┘  snapshot   └────────▲─────────┘          └───────────┘  │
│         │                              │ tick(Instant)                     │
│  ┌──────▼───────┐   ┌──────────────┐   │   ┌─────────────────────────────┐ │
│  │ TrayIcon     │   │ Scheduler    │───┘   │ MediaSession (SMTC)         │ │
│  │ + hotkeys    │   │ waitable tmr │       │ MediaEtiquette (GSMTC)      │ │
│  └──────────────┘   └──────────────┘       └─────────────────────────────┘ │
│                       Store (JSON) ◀──── engine state on every change      │
└────────────────────────────────────────────────────────────────────────────┘
```

### 3.1 Core (`src/core`, already scaffolded)
- `Instant` holds both `steady_clock` and `system_clock` readings. Countdowns and stopwatches use the **monotonic** clock (immune to clock adjustments). Alarms use **wall** time in a `std::chrono::time_zone`.
- `Timer` is one of three kinds. All share a 4-state lifecycle: `Idle → Running ⇄ Paused`, `Running → Ringing → (dismiss|snooze)`.
- `TimerEngine` provides add/remove/start/pause/reset/lap/dismiss/snooze. `tick(now)` returns ringing events. `timeUntilNextDeadline()` drives scheduling, and `primary()` picks the timer to surface.
- `next_occurrence()` computes the next alarm firing. It handles weekday masks, DST gaps (fires at the transition) and DST overlaps (fires at the earlier instant).
- The core never reads a clock, never sleeps and never touches Win32. This is what keeps it testable.

### 3.2 Scheduling: no polling
- *Implemented in M3* (`Services/Scheduler`). `AppState::Reschedule` arms a waitable timer for `min(next deadline, next visible change, pending save)`: a **high-resolution** one for frame-rate changes (a running stopwatch, 40 ms; a countdown's progress ring, `duration / 500` clamped to 40 ms–1 s), otherwise a plain one with 50 ms tolerance so Windows can coalesce it. Visible means the main window is shown and not minimised, or a compact overlay is open; then times refresh at least once a second, and a playing media session's position every 250 ms. Minimised, only the taskbar progress moves (every `duration / 200`, at least 1 s). Hidden in the tray, nothing is redrawn: the media flyout says "Ends at 10:58 PM" and moves its own progress bar, and the tray tooltip is refreshed when the pointer rests on the icon. So a hidden Clepsy wakes only for deadlines, whether or not a countdown is running.
- The next alarm also arms an **absolute** waitable timer (a UTC `FILETIME`), which follows wall-clock changes by itself. Settings › Background › *Wake this PC for alarms* (off by default; one setting rather than per alarm) sets `fResume`, subject to the power plan's "Allow wake timers". While anything rings, `SetThreadExecutionState(ES_SYSTEM_REQUIRED | ES_DISPLAY_REQUIRED)` keeps the PC from dropping back to sleep after an unattended wake.
- A hidden top-level window receives `WM_TIMECHANGE`, `WM_SETTINGCHANGE` (time-zone key changed) and `WM_POWERBROADCAST` (resume). Clepsy ticks first, so alarms the jump went past ring, then re-derives armed alarms from the new clock (`TimerEngine::rescheduleAlarms`) or zone (`setTimeZone`; the zone is re-read from Windows and mapped to IANA with ICU, because the C++ runtime caches it). Snoozes keep their instant. An alarm found more than 15 minutes late (the PC slept through it) is *missed*: not rung, and re-armed for its next day, or turned off if it was one-time. On resume, if the steady clock didn't count the time asleep, running countdowns and stopwatches are caught up.
- **App closed** *(implemented in M4, `Notifications::HandOver`)*: when Clepsy quits, or Windows signs out or shuts down (`WM_ENDSESSION`), running countdowns and armed alarms become `ScheduledToastNotification`s: every occurrence in the next 14 days, at most 200 (`TimerEngine::upcomingRings`). Windows plays the item's sound and handles Snooze and Dismiss itself (`activationType="system"`), so Clepsy isn't started for them. The next launch takes the schedule back, except toasts the user snoozed there, which Clepsy can't know about. The hand-over runs on a worker thread, because COM refuses calls made while handling a message sent from another process. A snoozed alarm keeps its snooze across a restart. Limits: nothing is handed over if Clepsy crashes or is killed; the times don't follow a time-zone change made while it is closed; Windows doesn't wake the PC for them.

### 3.3 Media-control integration (the headline feature)
1. **"Now playing" timer (SMTC).** `ISystemMediaTransportControlsInterop::GetForWindow(hwnd)` gives a desktop app its own `SystemMediaTransportControls`. The focused timer is shown with:
   - Title = label, Artist = `03:12 left` / `Ringing`, Album = `Clepsy`
   - Thumbnail = generated progress-ring image (rendered with `RenderTargetBitmap` into an `InMemoryRandomAccessStream`)
   - Timeline (Start/End/Position), so the flyout draws a progress bar
   - PlaybackStatus Playing/Paused mirrors Running/Paused
   - Updated at most once per second, and only while the value changes
2. **Buttons → actions.** Media buttons arrive on a worker thread and are marshalled to the UI thread with `DispatcherQueue::TryEnqueue`. They map as follows:
   - Play/Pause: toggle the focused timer. If it is ringing: dismiss.
   - Next/Prev: cycle focus through the active timers.
   - Stop: reset.
   - FastForward/Rewind: add or subtract 1 minute (countdowns).
   - Double-press Play/Pause while ringing: snooze.
3. **Media etiquette (GSMTC).** When an alarm fires, `GlobalSystemMediaTransportControlsSessionManager` lists other apps' sessions (Spotify, browser, etc.). Clepsy pauses each one that is *playing*, remembers them, and resumes them after dismiss. This is a per-alarm option: **Pause**, **Duck** (lower its volume through `IAudioSessionManager2` by process id), or **Ignore**.
4. **Coexistence.** Windows sends media keys to the most recently active session. Clepsy enables its SMTC only while a timer is running or ringing (setting `IsEnabled(false)` otherwise), so it doesn't take the play/pause key from your music player when idle. The exception is the timer it was just showing: paused, it stays in the flyout, so Play resumes it, until another app starts playing, another timer runs or Clepsy restarts (`TimerEngine::mediaTimer`). If a media key paused it, it stays even while other timers run. A setting, **"Media keys control timers"**, can be *Always*, *While a timer is running* (the default) or *Never*.

**Known risk / spike:** desktop SMTC sessions without active audio playback have historically been shown inconsistently in the flyout on some builds. The M0 skeleton wires SMTC, so this can be verified on the target OS right away. Fallback: play a silent `MediaPlayer` stream while a timer is focused (well-known workaround), or register `RegisterHotKey` for `VK_MEDIA_PLAY_PAUSE` only while a timer rings.

### 3.4 Now-playing monitor (other apps' media)
Clepsy shows what is playing in *other* apps (Spotify, Chrome/Edge tabs, Windows Media Player, etc.): title, artist, current position and duration. It reads the same data Windows shows in its media flyout, and it ties that into timers.

**Feasibility: yes.** It uses public WinRT APIs in `Windows.Media.Control`, and an unpackaged desktop app can call them with no special permission:
- `GlobalSystemMediaTransportControlsSessionManager::RequestAsync()` lists all sessions (`GetSessions()`) and the session Windows considers current (`GetCurrentSession()`). Events: `SessionsChanged`, `CurrentSessionChanged`.
- Per session:
  - `GetTimelineProperties()` returns `StartTime`, `EndTime`, `Position`, `LastUpdatedTime` and seek bounds.
  - `GetPlaybackInfo()` returns status (playing/paused), `PlaybackRate` and the controls the app supports.
  - `TryGetMediaPropertiesAsync()` returns title, artist, album and a thumbnail stream.
  - `SourceAppUserModelId` identifies the source app (e.g. `Spotify.exe`, `chrome`).
  - Change events: `TimelinePropertiesChanged`, `PlaybackInfoChanged`, `MediaPropertiesChanged`.
- Sessions can also be controlled: `TrySeekAsync`, `TryTogglePlayPauseAsync`, `TrySkipNextAsync`.

**Caveats the design has to absorb:**
- **Position is a snapshot, not a live value.** Apps publish their position on play, pause, seek or track change, and some publish it every few seconds. Clepsy extrapolates the live value: `position + (now − LastUpdatedTime) × PlaybackRate` while playing, clamped to `EndTime`. It re-syncs on every `TimelinePropertiesChanged`.
- **Not every app reports a timeline.** Spotify and most native players do. In browsers it depends on the site calling the Media Session API's `setPositionState()`: YouTube, YouTube Music and Spotify Web do; many sites don't, and send only title/artist. When `EndTime == 0`, show title/artist with a "no timeline" state instead of `00:00 / 00:00`.
- **Browsers expose one session per tab that plays media**, all under the same browser AUMID. List them separately, using the media title to tell them apart.
- **Clepsy's own SMTC session** shows up in the list too. Filter it out by matching its own AUMID (`Clepsy.Clepsy`).
- **MSIX packaging (if Clepsy goes to the Store):** confirm a full-trust MSIX can still call these APIs without the restricted `globalMediaControl` capability. Unpackaged builds are unaffected.

**Features:**
1. **Now-playing strip.** A compact row at the top of the main window and in mini mode: thumbnail, `Title — Artist`, `2:41 / 4:05` and a thin progress bar. It follows the system's current session by default, and a chevron switches between sessions. Clicking the progress bar seeks; transport buttons call `TryTogglePlayPauseAsync` / skip.
2. **Track-aware timers**, which make this more than a duplicate of the flyout:
   - **"End of track" sleep timer:** pause all media when the current track ends (watch for a track change, or `position ≥ EndTime − 1 s`). Also "after N more tracks" and "at the next track boundary after 30 min", so music doesn't stop mid-song.
   - **"Remaining in track" countdown:** a live countdown card bound to the media session instead of a fixed duration. It is paused while the media is paused.
   - **Alarm hand-off:** if a session is playing when an alarm fires, the alarm waits for the end of the track (up to a configurable grace period) before applying the etiquette from 3.3.
3. **Tray and tooltip:** the tray tooltip shows the next timer deadline *and* `♪ 1:24 left in "Song"`.

**Implementation sketch:** a `NowPlayingMonitor` class in `src/app` owns the session manager. It subscribes to the change events (raised on worker threads, then posted to the UI thread like the SMTC buttons) and keeps a `NowPlayingSnapshot { aumid, title, artist, position, end, rate, lastUpdated, status, thumbnail }`. Extrapolating the position is pure logic, so `media_position(snapshot, now)` lives in `src/core` and is unit-tested. The strip repaints once per second only while a session is playing, using the same scheduler as timers (no extra polling).

### 3.5 Notifications & sound
- *Implemented* (`Services/Notifications`): a toast for every timer or alarm that rings, through `ToastNotificationManager` (the Windows App SDK's `AppNotificationManager` reports itself unsupported in a self-contained unpackaged app). Instead of a Start-menu shortcut, Clepsy registers `Clepsy.Clepsy` under `HKCU\Software\Classes\AppUserModelId` (name, icon, `CustomActivator`) and its COM activator under `HKCU\Software\Classes\CLSID`, then serves clicks with `CoRegisterClassObject` while running. The media flyout ignores that registration and names an app only by a Start menu shortcut with its AppUserModelID, so `Services/StartMenu` makes one if none works. The toast is removed when the item is dismissed or snoozed in the app, and all of them when Clepsy quits.
- Toasts use `scenario="alarm"` (or `"reminder"`, see Do Not Disturb below), so they stay on screen until answered, and are silent (Clepsy plays the sound). They have a snooze-length selection (5, 10, 15, 30 minutes, 1 hour, plus the item's own length), Snooze and Dismiss; an alarm's text names the media it paused. Clicking the toast opens Clepsy. The in-app banner has Snooze too. Countdowns add a **+1 min** button, except on the notifications Windows shows after Clepsy has quit.
- *Implemented* (`Services/Sounds`): XAudio2 loops Windows' own alarm sounds (`%WINDIR%\Media\Alarm01–10.wav`) on the default device. Alarms rise from 10% to full volume over 30 seconds; countdowns start at full volume. The fade is computed up front into a first buffer that runs into the endless loop (`core/Wave`), so no timer turns the volume. If the audio device breaks down, playback restarts on the current default one; if XAudio2 can't play, `PlaySound` does.
- In-app: the taskbar button flashes until nothing rings any more, however that was answered; *still to do:* the ringing card pulses. The taskbar overlay icon and progress bar (`ITaskbarList3::SetProgressValue`) mirror the focused countdown.
- **Do Not Disturb / Focus assist** *(implemented)*: Settings › Notifications › *Let alarms ring in Do Not Disturb* and *Let timers ring in Do Not Disturb*, independent and both off by default. `core/RingStyle` decides per item whether it sounds, pops up, and uses the `alarm` or the `reminder` scenario.
  - On: `alarm`, with sound, whatever Windows says.
  - Off, Clepsy running: Clepsy reads `ToastNotificationManagerForUser.NotificationMode` (Windows 11, 10.0.23504 and later). While it isn't `Unrestricted`, the alarm or finished timer makes no sound, doesn't pause media, flash, take the media keys or keep the PC on, and its toast goes straight to the notification center (`SuppressPopup`); the app shows it as ringing and silent. `NotificationModeChanged` makes it ring if Do Not Disturb ends while it waits, and silences it if it starts.
  - Off, mode unreadable (Windows 10, earlier Windows 11: no documented API): `reminder`, and Clepsy still plays the sound, since a disturbance is better than a missed alarm.
  - Off, Clepsy closed: scheduled as `reminder`. Whether reminders get through Do Not Disturb is the user's choice in Windows (*Set priority notifications*); an app can neither read nor override it.
  - An alarm and a timer ringing together with different settings: the one that may ring is heard, and the in-app banner shows that one, so that Dismiss stops the sound. The silent one follows in the banner once nothing sounds.

### 3.6 UI
- **Main window:** a card per timer (label, big digits, progress ring, quick actions), in three filterable tabs (All / Alarms / Timers) and a `+` button. Drag to reorder.
- **Quick-add bar** with natural-language input: `25m`, `1h30 laundry`, `at 7:15 weekdays wake up`, `sw` (stopwatch). The parser lives in core and is unit-tested.
- **Tray icon:** a tooltip with the primary timer and the next alarm, plus a context menu to open Clepsy, pause/resume or dismiss active timers, and quit. Closing the window keeps Clepsy running in the notification area (Settings › Background, on by default). *Implemented in M2* (`Services/TrayIcon`).
- **Taskbar progress:** the taskbar button shows the primary countdown's progress, red while anything rings (`Services/Taskbar`, `ITaskbarList3`).
- **Mini mode:** an always-on-top compact pill showing the focused timer (with `DWMWA_WINDOW_CORNER_PREFERENCE` rounded corners).
- **Implemented (M2):** the WinUI 3 port of the design: navigation (Overview, Timers, Alarms, Stopwatch, Now playing, Settings), Mica, custom title bar with search, timer cards with progress rings, alarm rows with day chips, stopwatch laps, now-playing player and sessions list, sleep timer, compact-overlay windows, add/edit dialogs, theme setting. Pages live flat in `src/app` (`*.xaml` + code-behind, runtime classes in `Views.idl`); view models in `src/app/ViewModels`.
- Accessibility: UI Automation provider for cards (name, value, toggle pattern), high-contrast theme, full keyboard navigation, screen-reader announcements on ring.

### 3.7 Persistence
Implemented in `src/app/Services/Storage.cpp` (the file) and `StateJson.cpp` (its JSON, which the unit tests cover without touching the file) as `%LOCALAPPDATA%\Clepsy\state.json` (saved within 2 s of a change, and on exit). Example:
```json
{ "version": 1,
  "timers": [ { "id": 3, "kind": "countdown", "label": "Tea", "durationMs": 180000,
                "state": "running", "elapsedMs": 41250, "savedAt": "2026-12-17T08:00:00Z" } ],
  "settings": { "mediaKeys": "whileRunning", "alarmEtiquette": "pause", "snoozeMin": 9 } }
```
A countdown that was running when the app closed resumes with `elapsed += now - savedAt`. If it would already have finished, it shows as *"finished at 08:03"* rather than ringing late.

## 4. Repository layout

```
Clepsy/
├─ Clepsy.sln       app + tests (MSBuild); packages/ is the NuGet restore folder
├─ Directory.Build.props   shared settings, including the version
├─ src/core/        engine: Instant, Timer, TimerEngine, Format   (no Win32)
├─ src/app/         WinUI 3 app: pages (*.xaml), Controls/, ViewModels/, Services/, Assets/, Styles/
├─ tests/           core unit tests (CoreTests.vcxproj)
├─ .github/         CI and release workflows
├─ scripts/         dev-shell.ps1 (MSVC env), build.ps1, winget-manifest.ps1
├─ installer/       Inno Setup script
└─ docs/PLAN.md     this file
```

## 5. Milestones

| # | Milestone | Done when |
|---|---|---|
| M0 | Skeleton *(done)* | MSVC build. Core engine plus tests. D2D window lists demo timers. SMTC shows the selected timer, and media keys toggle and cycle it. |
| M1 | Core complete | Catch2. Quick-add parser. Countdown +/- adjust. Repeating-alarm edge cases (DST, TZ change, PC asleep across the fire time). JSON store round-trip. |
| M2 | Real UI *(done)* | WinUI 3 port of the design (all pages, dialogs, Mica with acrylic fallback, theming, compact overlay, JSON persistence, in-app alarm sound), tray icon with close-to-tray, taskbar progress, Windows 10 support. |
| M3 | Scheduling & power *(done)* | Waitable-timer scheduler (no polling), wake-from-sleep setting, `WM_TIMECHANGE`/time-zone/resume handling with missed alarms, zero wakeups while hidden. Measured by context switches of Clepsy's threads: hidden 0 per second idle and 0.1 with a countdown running (before: a 40 ms timer, always). |
| M4 | Notifications & sound *(done)* | Toasts with Snooze (length picker), Dismiss and, for countdowns, +1 min through a COM activator, AUMID registered in HKCU. XAudio2 alarm playback with a volume ramp. Scheduled toasts ring after Clepsy quits. |
| M5 | Media polish | Thumbnail rendering. FF/RW adjust. Media-etiquette pause/duck/resume. Media-keys setting. Now-playing monitor and strip with extrapolated position (§3.4). End-of-track sleep timer and track-bound countdowns. |
| M6 | Ship | Done: installer, `Clepsy.exe --quit`, winget manifest script. Left: code signing, winget submission, crash reporting via minidumps, accessibility pass. MSIX if Clepsy goes to the Store. |

## 6. Open questions
- ~~License~~: decided, MIT.
- Whether to publish to the Microsoft Store.
- ~~Minimum OS~~: decided, Windows 10 (2004, build 19041) and Windows 11. Windows 11-only features need fallbacks: Mica falls back to acrylic, Segoe Fluent Icons to Segoe MDL2 Assets (every glyph Clepsy uses exists in both), Segoe UI Variable to Segoe UI. The C++ runtime is linked statically, so the release zip needs no VC++ Redistributable.
- Bundled alarm sounds: commission or source CC0 sounds.
