# Native Windows Mission Control

A native Windows 11 overview of open windows, inspired by how macOS Mission Control organizes
windows and spaces. C++20, Win32, DWM thumbnails, DirectComposition. No Electron, no WebView,
no Explorer changes.

**Status: 0.8.0 — Phases 0–6 done.** See `docs/benchmarks/phase-1.md` … `phase-6.md` for what
works, what was measured and the known issues.

## Download

Get the zip from [Releases](https://github.com/sangnpdev/MacMissionControl/releases), extract it anywhere and run
`MissionControl.exe`. Windows 11 x64; nothing to install. The exe is not signed, so SmartScreen may warn: click
**More info**, then **Run anyway**. Moving windows between desktops and the smoothest previews need Windows build 26200;
on other builds those parts fall back or stay off (ADR-010, ADR-011).

To publish a release: set the version in `CMakeLists.txt`, commit, then push a tag with that version, for example
`git tag v0.8.0 && git push origin v0.8.0`. `.github/workflows/build.yml` builds, runs the unit tests and attaches the zip.

## Build

Requirements: Visual Studio 2022 or later with the C++ x64 toolset and Windows SDK 10.0.22000+
(developed with VS 2026 / MSVC 14.50 / SDK 10.0.26100). CMake and Ninja come with Visual Studio.

```powershell
scripts\build.ps1                 # Release build + unit tests
scripts\build.ps1 -Config Debug
```

Output: `build\Release\MissionControl.exe`, `mc_testwin.exe`, `unit_tests.exe`, `integration_tests.exe`.

## Run

```powershell
build\Release\MissionControl.exe                 # resident; Win+Tab (or Ctrl+Alt+Space) toggles the overview
build\Release\MissionControl.exe --show          # also opens the overview immediately
build\Release\MissionControl.exe --no-takeover   # leave Win+Tab to Windows Task View
build\Release\MissionControl.exe --quit          # stops the running instance (Win+Tab goes back to Task View)
```

Release package: `scripts\package.ps1` → `dist\MissionControl-<version>-x64.zip`.

The app shows an icon in the notification area: click it to open the overview; right-click for
**Start with Windows** and **Quit**. Start with Windows writes one per-user value
(`HKCU\Software\Microsoft\Windows\CurrentVersion\Run\MissionControl`) only when you tick it, and
removes it when you untick it; it also shows in Settings › Apps › Startup. From a script:
`MissionControl.exe --autostart on|off`.

App icon: `resources\app-icon.png` → `scripts\make-icon.ps1` → `resources\app.ico` (16–256 px).

In the overview: click a window (or select it with the arrow keys and press `Enter`) to switch to
it; click the background or press `Esc` to go back. Scroll down (two-finger swipe or wheel) to
scrub the overview closed. `Space` enlarges the selected window (Quick Look); `Space`, `Esc` or a click
outside puts it back. Windows of the same app are placed next to each other (ADR-015). Click a tile in the top strip to go to that desktop and leave the overview
(`Alt`+click stays in it). Drag a window over the others to rearrange them: they slide out of the way, `Esc` puts everything back, and the arrangement is kept until the app quits (ADR-012). Drag a window onto a tile to move it to that desktop, or onto `+` for a new one (Windows build 26200 only, see ADR-010;
off with `"integration": {"moveBetweenDesktops": false}`); scroll sideways, `Ctrl+←`/`Ctrl+→` or `1`–`9` switch virtual desktops and stay; `Ctrl+N` or the `+` tile creates one. Launching the exe again while it runs toggles the overview;
`MissionControl.exe --desktop next|prev|new|N` sends a desktop command to it.

Window previews move as composition visuals on Windows build 26200, which is much smoother with many windows (ADR-011), and are kept for the next open (ADR-013). Other
builds use plain DWM thumbnails. To use those everywhere: `"integration": {"compositionThumbnails": false}`.

Win+Tab takeover is a low-level keyboard hook owned by the app (ADR-005): no Windows setting is
changed, and if the app quits or crashes, Win+Tab opens Windows Task View again. Turn it off with
`"integration": {"takeoverWinTab": false}` in the config or `--no-takeover`. The taskbar Task View
button keeps opening Windows Task View. With `"integration": {"winKeyAlone": true}` (off by default), a tap of
the Win key on its own also opens the overview instead of Start; Start still opens by click or Ctrl+Esc.

The always-on hotkey (default `Ctrl+Alt+Space`) is set with `"integration": {"hotkey": "Ctrl+Shift+Alt+Space"}`
(Ctrl, Alt, Shift, Win + one of A-Z, 0-9, F1-F24, Space, arrows). It is a `RegisterHotKey`, so it also answers
synthetic keys: to open the overview with a three-finger swipe up, set that gesture to this chord in Settings ›
Bluetooth & devices › Touchpad › Advanced gestures › Custom shortcut (the Win+Tab hook ignores synthetic Win+Tab).

App Exposé (`"integration": {"appExposeHotkey": "Ctrl+Shift+Alt+Down"}`, the default) opens the overview with only the
windows of the foreground app (same exe), without the desktop strip; pressing it again closes it. Set the three-finger
swipe down to this chord to get the macOS gesture.

Log: `%LOCALAPPDATA%\MissionControl\mc.log` (rewritten on every start).

With Windows "Animation effects" off (Settings › Accessibility › Visual effects), the overview fades instead of moving windows.

### Configuration

Copy `resources\config.default.json` to `%LOCALAPPDATA%\MissionControl\config.json` and edit it
(springs, easings, durations, stagger, dim, hover, desktop transition, gesture, blur). Restart the
app to apply. Any error rejects the whole file; the log lists each error with its key path.

### Velora Effects

Opt-in native GPU desktop effects (`D3D11 + Direct2D 1.1 + DirectComposition` click-through per-monitor overlays, off by default with zero idle overhead).
Right-click the notification-area icon for **Velora Effects** (quick toggle) and **Velora Effects Settings & Studio...**, or launch with:

```powershell
build\Release\MissionControl.exe --effects-settings
```

Settings and user presets persist atomically in `%LOCALAPPDATA%\MissionControl\effects.json`. Effects suspend automatically during Mission Control transitions, session lock, fullscreen apps, and battery saver.

### Animation demo

```powershell
build\Release\mc_animdemo.exe                                     # uses %LOCALAPPDATA%\MissionControl\config.json if present
build\Release\mc_animdemo.exe --config resources\config.default.json
```

One panel per primitive: easing, springs, stagger, scale/hover, translation with interruption,
opacity/dim, desktop switch with parallax, gesture (drag it), shared transition. `R` reloads the
config while it runs; `Esc` quits.

The app changes no system settings, registry keys or shortcuts. Win+Tab still opens Task View.

## Test

```powershell
build\Release\unit_tests.exe
build\Release\integration_tests.exe build\Release\mc_testwin.exe   # needs a desktop session; opens test windows
build\Release\desktop_tests.exe        # CHANGES the session briefly: creates, switches, removes one desktop
scripts\desktop-smoke.ps1              # same, driving the running overview; restores the start state
scripts\ui-smoke.ps1                   # keyboard focus and scroll gesture via messages posted to the overlay only
scripts\takeover-smoke.ps1             # INJECTS Win+Tab: takeover works, and Task View returns after killing the app
scripts\stress.ps1                     # 200 rapid toggles, simulated display change/resume, 30 desktop switches
```

## Benchmark

```powershell
benchmarks\run-phase1.ps1                                  # idle 300 s + 5/10/20/30 windows x 10 cycles
benchmarks\run-phase1.ps1 -SoakCycles 200 -IdleSeconds 0   # add a soak with window churn
```

Results go to `benchmarks\results\` (`summary.csv`, per-frame `frames_*.csv`, per-sample `samples_*.csv`).
The overlay takes over the screen while the benchmark runs.

## Layout

| Path | Content |
|---|---|
| `src/animation` | Pure animation engine: Bézier, analytic spring, curves, stagger |
| `src/ui` | Pure overview layout |
| `src/window` | Window filter (pure) and Win32 enumeration/activation |
| `src/preview` | RAII DWM thumbnail |
| `src/rendering` | DComp chrome and the compositor-clock frame thread |
| `src/app` | Lifecycle, overlay window, input, CLI |
| `docs/` | Research, architecture, ADRs, benchmark reports |

## License

MIT, see `LICENSE`.
