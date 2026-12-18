<p align="center">
  <img src="resources/app-icon.png" width="112" alt="VeloraLumina icon">
</p>

<h1 align="center">VeloraLumina</h1>

<p align="center">
  A native Windows 11 desktop experience: a Mission Control-style overview of every open window,<br>
  virtual desktops, window tiling and opt-in GPU desktop effects.<br>
  C++20 · Win32 · DWM thumbnails · DirectComposition. No Electron, no WebView, no Explorer patching.
</p>

<p align="center">
  <a href="https://github.com/sangnpdev/VeloraLumina/releases/latest"><img alt="Release" src="https://img.shields.io/github/v/release/sangnpdev/VeloraLumina?label=release"></a>
  <a href="https://github.com/sangnpdev/VeloraLumina/actions/workflows/build.yml"><img alt="Build" src="https://github.com/sangnpdev/VeloraLumina/actions/workflows/build.yml/badge.svg"></a>
  <img alt="Platform" src="https://img.shields.io/badge/Windows%2011-x64-0078D4">
  <a href="LICENSE"><img alt="License: MIT" src="https://img.shields.io/badge/license-MIT-green"></a>
</p>

---

**Status: 0.9.6.** Phases 0–6 done. What works, what was measured and the known issues:
[`docs/benchmarks/phase-1.md`](docs/benchmarks/phase-1.md) … [`phase-6.md`](docs/benchmarks/phase-6.md).

Settings stay in `%LOCALAPPDATA%\MissionControl\`, so existing configs keep working. Upgrading from a version before
0.9.2: the app is now `VeloraLumina.exe`; if Start with Windows was on, untick and tick it again so it points to the new exe.

## Highlights

- **Overview on Win+Tab.** All windows spread out with spring animations; windows of the same app sit together (ADR-015).
- **Virtual desktops.** A desktop strip on top: switch, create, and drag windows between desktops (ADR-003, ADR-010).
- **Smooth previews.** On build 26200, previews are composition visuals and are kept between opens (ADR-011, ADR-013).
- **Gestures.** Scroll or swipe to scrub the overview closed; three-finger swipes map to the hotkeys.
- **Quick Look and App Exposé.** `Space` enlarges a window; one chord shows only the foreground app's windows.
- **Traffic lights and tiling (experimental, off by default).** macOS-style buttons on app windows, with a nine-layout
  tiling menu on the green dot (ADR-008, ADR-009).
- **Velora Effects (opt-in).** GPU desktop effects in click-through overlays, zero idle cost when off.
- **Leaves your system alone.** No Windows setting, policy or shortcut is changed. Quit the app and everything is back.

## Download

1. Get `VeloraLumina-<version>-x64.zip` from [Releases](https://github.com/sangnpdev/VeloraLumina/releases/latest).
2. Extract it anywhere and run `VeloraLumina.exe`. Nothing to install; Windows 11 x64.
3. The exe is not signed. If SmartScreen warns, click **More info**, then **Run anyway**.

Moving windows between desktops and the smoothest previews need Windows build 26200. On other builds those parts fall
back or stay off (ADR-010, ADR-011).

## Keys and gestures

| Action | Input |
|---|---|
| Open / close the overview | `Win+Tab` or `Ctrl+Alt+Space` |
| Switch to a window | Click it, or arrow keys + `Enter` |
| Leave the overview | `Esc`, click the background, or scroll down |
| Quick Look | `Space` (again, `Esc` or a click outside to put it back) |
| Rearrange windows | Drag a window over the others (`Esc` undoes) |
| Move a window to a desktop | Drag it onto a desktop tile, or onto `+` for a new one |
| Go to a desktop | Click its tile (`Alt`+click stays in the overview) |
| Switch desktop and stay | Scroll sideways, `Ctrl+←` / `Ctrl+→`, or `1`–`9` |
| New desktop | `Ctrl+N` or the `+` tile |
| App Exposé | `Ctrl+Shift+Alt+Down` |

The app lives in the notification area. Click the icon to open the overview. Right-click for **Open Control Center...**,
**Start with Windows**, **Velora Effects** and **Quit**.

**Control Center** is one native window (Direct2D, Mica) for every setting: Home, Mission Control, Traffic Lights,
Velora Effects, and System & About. Changes apply at once and are saved to `config.json`.

With Windows "Animation effects" off (Settings › Accessibility › Visual effects), the overview fades instead of moving
windows.

## Command line

```powershell
VeloraLumina.exe                          # resident; Win+Tab (or Ctrl+Alt+Space) toggles the overview
VeloraLumina.exe --show                   # also opens the overview immediately
VeloraLumina.exe --no-takeover            # leave Win+Tab to Windows Task View
VeloraLumina.exe --quit                   # stop the running instance (Win+Tab goes back to Task View)
VeloraLumina.exe --autostart on|off       # Start with Windows
VeloraLumina.exe --desktop next|prev|new|N  # send a desktop command to the running instance
VeloraLumina.exe --control-center         # open Control Center
VeloraLumina.exe --effects-settings       # open Control Center on the Velora Effects page
```

Launching the exe again while it runs toggles the overview.

## Configuration

Copy [`resources/config.default.json`](resources/config.default.json) to `%LOCALAPPDATA%\MissionControl\config.json`
and edit it. Restart the app to apply. Any error rejects the whole file; the log lists each error with its key path.
The file holds springs, easings, durations, stagger, dim, hover, desktop transition, gesture and blur.

Useful `integration` keys:

| Key | Default | Effect |
|---|---|---|
| `takeoverWinTab` | `true` | `false` gives Win+Tab back to Windows Task View |
| `winKeyAlone` | `false` | `true`: a tap of Win alone opens the overview. Start still opens by click or `Ctrl+Esc` |
| `hotkey` | `Ctrl+Alt+Space` | Always-on hotkey: Ctrl, Alt, Shift, Win + A–Z, 0–9, F1–F24, Space or an arrow |
| `appExposeHotkey` | `Ctrl+Shift+Alt+Down` | App Exposé chord; press it again to close |
| `moveBetweenDesktops` | `true` | Drag windows between desktops (build 26200 only) |
| `compositionThumbnails` | `true` | `false` uses plain DWM thumbnails everywhere |

**Touchpad gestures.** The hotkeys are `RegisterHotKey` chords, so they also answer synthetic keys. In Settings ›
Bluetooth & devices › Touchpad › Advanced gestures, set the three-finger swipe up to `hotkey` and the swipe down to
`appExposeHotkey`. That gives the macOS gestures. (The Win+Tab hook ignores synthetic Win+Tab.)

## Velora Effects

Opt-in native GPU desktop effects: per-monitor `D3D11 + Direct2D 1.1 + DirectComposition` overlays. They are
click-through and never take focus. They are off by default and cost nothing while off.

- Turn them on from the tray menu, or open the Velora Effects page in Control Center (`--effects-settings`).
- Settings and user presets are saved atomically in `%LOCALAPPDATA%\MissionControl\effects.json`.
- Effects pause on their own during Mission Control transitions, session lock, fullscreen apps and battery saver.

Specification: [`docs/docs-effects/`](docs/docs-effects/README.md).

## Privacy and system changes

- **No system changes.** No Windows setting, policy, shortcut or Explorer file is changed.
- **Win+Tab takeover** is a low-level keyboard hook owned by the app (ADR-005). If the app quits or crashes, Win+Tab
  opens Task View again. The taskbar Task View button always opens Windows Task View.
- **One registry value, only on request.** Start with Windows writes
  `HKCU\Software\Microsoft\Windows\CurrentVersion\Run\MissionControl` when you tick it and removes it when you untick it.
  It also shows in Settings › Apps › Startup.
- **Network.** The app makes no network requests by default. Only the weather-driven dynamic effect, when you turn it
  on and give a city or coordinates, asks `api.open-meteo.com` (and `geocoding-api.open-meteo.com` for a city name)
  for the current weather.
- **Files.** Log: `%LOCALAPPDATA%\MissionControl\mc.log`, rewritten on every start. Crash dumps go to the same folder.

## Build from source

Requirements: Visual Studio 2022 or later with the C++ x64 toolset and Windows SDK 10.0.22000+ (developed with VS 2026,
MSVC 14.50, SDK 10.0.26100). CMake and Ninja come with Visual Studio.

```powershell
scripts\build.ps1                 # Release build + unit tests
scripts\build.ps1 -Config Debug
scripts\package.ps1               # dist\VeloraLumina-<version>-x64.zip
```

Output in `build\Release\`: `VeloraLumina.exe`, `mc_testwin.exe`, `unit_tests.exe`, `integration_tests.exe`.

App icon: `resources\app-icon.png` → `scripts\make-icon.ps1` → `resources\app.ico` (16–256 px).

### Animation demo

```powershell
build\Release\mc_animdemo.exe                                     # uses %LOCALAPPDATA%\MissionControl\config.json if present
build\Release\mc_animdemo.exe --config resources\config.default.json
```

One panel per primitive: easing, springs, stagger, scale/hover, translation with interruption, opacity/dim, desktop
switch with parallax, gesture (drag it), shared transition. `R` reloads the config while it runs; `Esc` quits.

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

Results go to `benchmarks\results\` (`summary.csv`, per-frame `frames_*.csv`, per-sample `samples_*.csv`). The overlay
takes over the screen while the benchmark runs.

## Project layout

| Path | Content |
|---|---|
| `src/animation` | Pure animation engine: Bézier, analytic spring, curves, stagger |
| `src/ui` | Pure overview layout |
| `src/window` | Window filter (pure) and Win32 enumeration/activation |
| `src/preview` | RAII DWM thumbnail |
| `src/rendering` | DComp chrome and the compositor-clock frame thread |
| `src/effects` | Velora Effects: overlays, particles, settings and studio |
| `src/app` | Lifecycle, overlay window, input, CLI |
| `docs/` | Research, architecture, [ADRs](docs/decisions/), benchmark reports |

## Releasing

Set the version in `CMakeLists.txt`, commit, then push a tag with that version, for example
`git tag v0.9.6 && git push origin v0.9.6`. [`build.yml`](.github/workflows/build.yml) builds, runs the unit tests,
checks the tag against the version and publishes the zip as a GitHub release.

## License

MIT, see [`LICENSE`](LICENSE).
