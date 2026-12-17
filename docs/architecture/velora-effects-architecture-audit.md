# Velora Effects — Phase 01 Architecture Audit

- **Audit Date:** 2026-12-17
- **Repository:** `D:\Program\MacOS` (existing product/executable identity: `MissionControl.exe` v0.8.0; prospective product brand in Effects Specification: **Velora**)
- **Git Commit:** `f17658c0bb71e3a045ef26e4bebeb13f2ceb2f91` (`chore: release 0.8.0`)
- **Working Tree Before Audit:** Clean tracked tree; untracked `docs/docs-effects/` (27 specification files).
- **Audit Mode:** Read-only code inspection (zero production source modifications; `AGENTS.md` updated with Velora Effects rules per Phase 01 scope).
- **Authoritative Spec Reference:** `docs/docs-effects/02-ARCHITECTURE-AUDIT.md` (`A-01`–`A-06`), `01-MANDATORY-RULES.md` (`M-01`–`M-20`).

> **Status Legend:** `VERIFIED` (confirmed directly in source/build/runtime), `PROPOSED` (recommended design not yet implemented), `UNVERIFIED` (documented or plausible, not runtime-tested in this phase), `PASS` / `FAIL` / `BLOCKED` / `NOT TESTED`.

---

## 1. Repository Inventory & Actual Technology Stack (`A-01`)

### 1.1 Actual Technology Stack (`VERIFIED`)

Contrary to the provisional Rust/GPUI assumptions in `docs/docs-effects/02-ARCHITECTURE-AUDIT.md` and `04-RENDERING-SPECIFICATION.md`, the actual repository contains **zero Rust code, zero Cargo manifests, and zero third-party C++ package managers**:

| Dimension | Verified Implementation | Source Evidence | Status |
|---|---|---|---|
| Programming Language | **C++20** (`CMAKE_CXX_STANDARD 20`, `/W4 /permissive- /utf-8 /EHsc`) | `CMakeLists.txt:4-11` | `VERIFIED` |
| Compiler / Toolchain | **MSVC 14.50** (Visual Studio 2026 Community), **CMake 4.2**, **Ninja**, **Windows SDK 10.0.26100** | `CMakeLists.txt:8-10`, `scripts/build.ps1:6-18` | `VERIFIED` |
| CRT Linkage | Static CRT (`MultiThreaded` / `MultiThreadedDebug`) — zero redistributable dependency | `CMakeLists.txt:6` | `VERIFIED` |
| Application Framework | Native **Win32** (`WIN32` subsystem, `wWinMain`, raw `HWND`/message loop, Common Controls v6) | `CMakeLists.txt:34`, `src/app/main.cpp:53`, `resources/app.manifest:4-6` | `VERIFIED` |
| Graphics / Composition | **Direct3D 11** + **Direct2D 1.1** + **DirectWrite** + **WIC** + **DXGI 1.3** + **DirectComposition** (`IDCompositionDesktopDevice`) + **DWM Thumbnail API** | `CMakeLists.txt:56`, `src/rendering/scene_renderer.cpp:32-48`, `src/preview/thumbnail.cpp` | `VERIFIED` |
| DPI Awareness | **Per-Monitor-V2** via application manifest (`<dpiAwareness>PerMonitorV2</dpiAwareness>`) | `resources/app.manifest:15` | `VERIFIED` |
| Privilege Level | Normal user (`asInvoker`, `uiAccess="false"`) | `resources/app.manifest:19` | `VERIFIED` |
| External Dependencies | **None** (100% Windows system DLLs + in-house pure C++20 `mc_core` static library) | `CMakeLists.txt:15-56` | `VERIFIED` |
| Product / Package Identity | `MissionControl.exe` v0.8.0 (`Mission Control for Windows`), mutex `Local\MissionControl.PoC`, data dir `%LOCALAPPDATA%\MissionControl\` | `CMakeLists.txt:2`, `resources/version.rc:24-28`, `src/app/main.cpp:98`, `src/diagnostics/log.cpp:20` | `VERIFIED` |
| License | MIT (`LICENSE`) | `LICENSE`, `README.md:136` | `VERIFIED` |
| CI / Packaging | GitHub Actions (`windows-latest`, `scripts/build.ps1`, `scripts/package.ps1` → `dist/MissionControl-<ver>-x64.zip`) | `.github/workflows/build.yml:1-56`, `scripts/package.ps1` | `VERIFIED` |

### 1.2 Directory Inventory Check

| Expected / Requested Path | Present? | Verified Contents |
|---|---|---|
| `src/` | Yes | 9 submodules (`animation`, `app`, `config`, `core`, `desktop`, `diagnostics`, `input`, `preview`, `rendering`, `ui`, `window`) |
| `tests/` | Yes | `unit_tests.cpp` (92 unit tests), `integration_tests.cpp` (14 DWM tests), `desktop_tests.cpp` (1 live desktop test), `test_main.h` |
| `benchmarks/` | Yes | `run-phase1.ps1`, `tiling-menu.ps1`, `testwin.cpp`, historical CSVs under `benchmarks/results/` |
| `experiments/` | Yes | `desktop-move/desktop_move_probe.cpp`, `visual-thumbnail/visual_thumbnail_probe.cpp`, and untracked/non-CMake `electron-titlebar/` (not built by `CMakeLists.txt`) |
| `resources/` | Yes | `app.manifest`, `app.ico`, `app-icon.png`, `config.default.json`, `version.rc` |
| `scripts/` | Yes | `build.ps1`, `package.ps1`, `desktop-smoke.ps1`, `ui-smoke.ps1`, `takeover-smoke.ps1`, `stress.ps1`, `screenshot.ps1`, `make-icon.ps1` |
| `.github/` | Yes | `workflows/build.yml` |
| `docs/` | Yes | `architecture/` (2), `benchmarks/` (6), `compatibility/` (1), `decisions/` (`ADR-001`–`ADR-015`), `technical-research/` (2), `docs-effects/` (27) |
| `sdk/`, `extensions/`, `tools/`, `docs/research/`, `docs/tabs/` | **No** | Do not exist in this repository (`VERIFIED`). |

---

## 2. Verified Current Architecture (`A-02`–`A-05`)

### 2.1 Application Core

| Area | Verified Implementation | File / Symbol Evidence | Status |
|---|---|---|---|
| Entry point | `wWinMain` installs `SetUnhandledExceptionFilter(&onCrash)`, initializes `mc::log`, parses CLI (`--show`, `--settings`, `--probe-hotkeys`, `--no-trim`, `--no-takeover`, `--hook-accept-injected`, `--bench*`, `--autostart`, `--config`, `--quit`, `--desktop`, `--crash-test`), enforces single instance via `Local\MissionControl.PoC` mutex (forwarding commands to `FindWindowW(L"MissionControlOverlay", nullptr)`), initializes STA COM (`COINIT_APARTMENTTHREADED`), runs `mc::App::run`. | `src/app/main.cpp:53-127` | `VERIFIED` |
| Main message loop | Event-driven loop using `MsgWaitForMultipleObjectsEx` waiting on `VirtualDesktopProvider::changeEvent()` + `QS_ALLINPUT`; dispatches `settings_.preTranslate(&msg)` before `TranslateMessage`/`DispatchMessageW`. Zero polling while idle. | `src/app/app.cpp:110-127` | `VERIFIED` |
| Threading model | **5 distinct execution contexts:**<br>1. **UI Thread** (`App`, `OverlayWindow`, `WindowManager`, `Tray`, `SettingsWindow`, `EdgeOverlays`, `TilingMenu`, WinEvent hooks).<br>2. **Compositor Thread** (`CompositorThread::run`, MTA COM, MMCSS `DisplayPostProcessing` / `AVRT_PRIORITY_HIGH`) — exclusively owns `SceneRenderer` (D3D11/D2D1/DComp/WIC/DWrite) and all `Thumbnail` (`HTHUMBNAIL`) objects.<br>3. **Keyboard Hook Thread** (`KeyboardHook::run`) — dedicated `GetMessageW` loop hosting `WH_KEYBOARD_LL`.<br>4. **Short-lived Detached Worker Thread** (`App::startMove`, MTA COM) — invokes ADR-010 `moveWindowToDesktop` so hung Explorer cannot stall UI.<br>5. **Win32 Thread Pool Callback** (`EdgeOverlays::addPidHooks` via `RegisterWaitForSingleObject`, opt-in only) — posts `kMsgPidGone` when covered processes exit. | `src/app/app.cpp:666-676`, `src/rendering/compositor_thread.cpp:142-183`, `src/input/keyboard_hook.cpp:37-63`, `src/app/edge_poc.cpp:1146-1176` | `VERIFIED` |
| Cross-thread communication | UI → Compositor: `std::mutex` + `std::deque<Command>` + auto-reset `HANDLE wake_` event (`CompositorThread::post`). Note: queue is currently **unbounded** (`std::deque`), drained in full each tick.<br>Compositor → UI: `PostMessageW(notify_, kMsgReady / kMsgEnterDone / kMsgExitDone)`.<br>Shared atomic state: `exitProgress_`, `running_`, `loseDevice_`. | `src/rendering/compositor_thread.h:141-145,166,181`, `src/rendering/compositor_thread.cpp:50-54,170-173` | `VERIFIED` |
| Memory & Resource Ownership | Strict RAII: `Microsoft::WRL::ComPtr` for all COM/D3D/D2D/DComp/WIC interfaces; move-only `Thumbnail` RAII wrapper; `std::unique_ptr` for `EdgePoc`/`TilingMenu`; explicit deterministic teardown order in `App::run` and `WM_DESTROY` (`hook_.stop()` → `tray_.remove()` → `comp_.stop()` → `UnregisterHotKey`). | `src/app/app.cpp:129-137,1296-1302`, `src/preview/thumbnail.h:24-31`, `src/rendering/scene_renderer.cpp:69-80` | `VERIFIED` |
| Error Handling & Diagnostics | All HRESULT / Win32 errors logged via `mc::log::check` / `mc::log::lastError` to `%LOCALAPPDATA%\MissionControl\mc.log` (truncated per run, `OutputDebugStringA` mirror, mutex-protected). Unhandled exceptions write `crash-YYYYMMDD-HHMMSS.dmp` via `MiniDumpWriteDump` (`MiniDumpNormal`) and terminate. | `src/app/main.cpp:17-32`, `src/diagnostics/log.cpp:16-60` | `VERIFIED` |
| Session & Power Lifecycle | Handles `WM_DISPLAYCHANGE`, `WM_DPICHANGED`, `WM_POWERBROADCAST` (`PBT_APMRESUMEAUTOMATIC` / `PBT_APMRESUMESUSPEND`), `WM_SETTINGCHANGE` (`SPI_SETDESKWALLPAPER`), and `TaskbarCreated`. **Missing:** No `WTSRegisterSessionNotification` (`WM_WTSSESSION_CHANGE` for Lock/Unlock) and no `PBT_APMSUSPEND` or battery-status (`PBT_POWERSETTINGCHANGE` / `GetSystemPowerStatus`) listeners yet. | `src/app/app.cpp:1047,1142-1144,1278-1295` | `VERIFIED` |

### 2.2 Window Management (`A-03`)

| Capability | Verified Current Implementation | File / Symbol Evidence | Available / Missing for Effects |
|---|---|---|---|
| Window enumeration | `WindowManager::enumerate` calls `EnumWindows` (top-to-bottom Z-order), gathers `WindowFacts` + `WindowInfo`. | `src/window/window_manager.cpp:31-102` | **Available** (snapshot-on-demand; includes `GetWindowTextW` & `WM_GETICON` which Effects do NOT need and must avoid per `M-06`). |
| Pure filtering | `includeWindow(WindowFacts, WindowFilterRules)` filters hidden, cloaked, own-process, non-current-desktop, tool/owned/no-activate (unless `WS_EX_APPWINDOW`), tiny (`<32×32`), titleless, and shell classes (`Progman`, `WorkerW`, `Shell_TrayWnd`, `Shell_SecondaryTrayWnd`). | `src/window/window_filter.cpp:7-17` | **Partial** — Effects need taskbar bounds separately (`Shell_TrayWnd`, `Shell_SecondaryTrayWnd`), should NOT require window title (`M-06`), and must include opaque blocker windows (e.g., owned dialogs, tool windows, excluded apps) in occlusion calculation even when excluded from deposition (`COL-02`). |
| Visible bounds | `DwmGetWindowAttribute(DWMWA_EXTENDED_FRAME_BOUNDS)` with `GetWindowRect` fallback; minimized windows use `GetWindowPlacement.rcNormalPosition` converted from workspace to screen coords. | `src/window/window_manager.cpp:60-79` | **Available** (exact physical-pixel visible bounds under PMv2). |
| Window lifecycle & move/resize events | **Overview (`App`):** Hooks `EVENT_OBJECT_DESTROY..HIDE` and `CLOAKED..UNCLOAKED` *only while overview is open*, debounced 100 ms.<br>**Traffic Lights (`EdgeOverlays`, opt-in):** Global `SHOW`, `UNCLOAKED`, `FOREGROUND`, plus per-PID `LOCATIONCHANGE`, `MOVESIZESTART..MINIMIZEEND`, `DESTROY..HIDE`, `CLOAKED..UNCLOAKED`, and temporary 2.5 s `REORDER` when unowned UWP overlays exist. | `src/app/app.cpp:140-154,947-958`, `src/app/edge_poc.cpp:971-974,1131-1186` | **Partial** — No always-on geometry tracker exists when `EdgeOverlays` is off; `App`'s hooks intentionally omit `LOCATIONCHANGE` and stop when idle. |
| Z-order & Occlusion | `EnumWindows` returns top-to-bottom Z-order, used for thumbnail registration order. **No 2D interval subtraction or occlusion mask engine exists.** | `src/window/window_manager.cpp:35`, `src/rendering/compositor_thread.cpp:491` | **Missing** — Must be built as pure geometry module for Effects (`COL-02`). |
| Virtual Desktop support | `WindowManager` uses public `IVirtualDesktopManager::IsWindowOnCurrentVirtualDesktop`. `VirtualDesktopProvider` reads `HKCU\...\Explorer\VirtualDesktops` (`VirtualDesktopIDs`, `CurrentVirtualDesktop`) and watches changes via `RegNotifyChangeKeyValue` event. `window_mover.cpp` uses build-26200-gated internal COM for drag-to-desktop only (ADR-010). | `src/window/window_manager.cpp:51-55`, `src/desktop/virtual_desktop_provider.cpp:84-151`, `src/desktop/window_mover.cpp:33-90` | **Available** — `RegNotifyChangeKeyValue` event + `DWMWA_CLOAKED` + `IVirtualDesktopManager` already give clean desktop-switch notification and per-window desktop filtering. |
| Multi-monitor & Mixed DPI | `virtualScreenRect()` (`SM_XVIRTUALSCREEN..SM_CYVIRTUALSCREEN`), `EnumDisplayMonitors`, `MonitorFromWindow`, `GetMonitorInfoW` (`rcMonitor` & `rcWork`), `GetDpiForMonitor(MDT_EFFECTIVE_DPI)`. Tested on negative-origin dual-monitor mixed-DPI (`-2880,0` @ 192 DPI + `0,0` @ 96 DPI). | `src/app/overlay_window.cpp:7-10`, `src/app/app.cpp:400-420,482-492`, `src/window/window_manager.cpp:78-85` | **Available** — Strong foundation; all layout/bounds are physical pixels. |
| Fullscreen detection | `coversItsMonitor(HWND)` exists as a static helper in `src/app/edge_poc.cpp:205-210` (checks `!IsZoomed` + `GetWindowRect` covering `rcMonitor`). **No `SHQueryUserNotificationState` (`QUNS_BUSY` / `QUNS_RUNNING_D3D_FULL_SCREEN` / `QUNS_PRESENTATION_MODE`) check exists.** | `src/app/edge_poc.cpp:205-210` | **Partial / Missing** — Needs `SHQueryUserNotificationState` + per-monitor borderless fullscreen check for Effects (`M-11`). |
| App exclusions & Elevated windows | `app_registry.cpp` (`RegistryData`, `AppSettings`, `WindowRule`, `resolvePolicy`) + `isSystemShellProcess` in `compat_engine.cpp` + `tokenReadable(pid)` elevation check in `edge_poc.cpp:143-151`. | `src/window/app_registry.h`, `src/window/compat_engine.h`, `src/app/edge_poc.cpp:143-151` | **Partial** — Elevated window geometry (`GetWindowRect` / `DWMWA_EXTENDED_FRAME_BOUNDS`) IS readable from normal integrity (confirmed by Win32 spec and `WindowManager::enumerate`), even though `OpenProcessToken` fails; `exeNameOf` via `PROCESS_QUERY_LIMITED_INFORMATION` may fail for PPL/protected/some elevated processes (`UNVERIFIED` edge case — must fail-safe). |
| Window Identity / HWND reuse | Raw `HWND` keys in `std::map<HWND, Rect>` / `std::unordered_map<HWND, ...>`. No `(HWND, generation)` logical identity token exists yet. | `src/app/app.h:136,185`, `src/app/edge_poc.h:185` | **Missing** — Effects MUST add `(HWND, generation)` tracking (`ARC-01`, `COL-04`, `SEC-01`). |

### 2.3 Rendering & Animation (`A-04`)

| Area | Verified Implementation | File / Symbol Evidence | Status |
|---|---|---|---|
| Graphics backend | D3D11 hardware device (`D3D11_CREATE_DEVICE_BGRA_SUPPORT`) → `IDXGIDevice` → `ID2D1Factory1` (single-threaded) → `ID2D1Device` → `IDCompositionDesktopDevice` (`DCompositionCreateDevice2`) + `IDWriteFactory` + `IWICImagingFactory`. | `src/rendering/scene_renderer.cpp:27-67` | `VERIFIED` |
| Composition tree | Single full-virtual-screen overlay `HWND` (`MissionControlOverlay`, `WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOREDIRECTIONBITMAP`, `WS_POPUP`) attached via `CreateTargetForHwnd(overlay, TRUE, &target_)`. Visual layers bottom-to-top: `backdropLayer_` → `focusLayer_` → `labelLayer_` → `trafficLayer_` → `stripLayer_` → `cardLayer_` → `controlLayer_`. | `src/app/overlay_window.cpp:21-23`, `src/rendering/scene_renderer.cpp:44-57` | `VERIFIED` |
| DWM integration | On build 26200 (`kAllowedBuild`), `Thumbnail::createVisual` calls undocumented `dwmapi.dll` ordinal 147 (`DwmpCreateSharedThumbnailVisual`) with `kTnpEnable3D` to insert live window previews into `cardLayer_` (ADR-011), keeping visuals invisible between opens (ADR-013). Fallback on all other builds or failure: public `DwmRegisterThumbnail` / `DwmUpdateThumbnailProperties`. | `src/preview/thumbnail.cpp:16-29,69-162` | `VERIFIED` |
| Transparent overlays | Two proven native mechanisms already in repo:<br>1. **DComp + `WS_EX_NOREDIRECTIONBITMAP`** (`MissionControlOverlay` / `SceneRenderer`) — GPU-accelerated, premultiplied BGRA (`DXGI_FORMAT_B8G8R8A8_UNORM`, `DXGI_ALPHA_MODE_PREMULTIPLIED`), zero GDI redirection surface.<br>2. **Layered GDI/D2D-DIB (`WS_EX_LAYERED | WS_EX_NOACTIVATE`)** (`EdgePoc`, `TilingMenu`) — CPU/D2D `UpdateLayeredWindow`, suitable only for tiny static/rarely animated chrome, NOT for 60–240 Hz full-screen particle rendering. | `src/app/overlay_window.cpp:21`, `src/rendering/scene_renderer.cpp:96`, `src/app/edge_poc.cpp:91-122`, `src/app/tiling_menu.h:68-74` | `VERIFIED` |
| Animation system | `mc::anim` (`CubicBezier`, closed-form `Spring`, `Curve`, `Track`, `AnimatedValue`, `VisualMotion`, `GestureTracker`, `staggerDelay`, `parallaxOffset`, `rubberBand`) — pure C++20, frame-rate independent, zero `<windows.h>`. | `src/animation/animation.h`, `src/animation/visual_motion.h`, `src/animation/gesture.h` | `VERIFIED` |
| Frame pacing | Compositor thread blocks indefinitely on `wake_` when `kind_ == TransitionKind::None` (0% idle CPU). While animating, paces via dynamically resolved `DCompositionWaitForCompositorClock(0, nullptr, 100)` with `DwmFlush()` fallback, under MMCSS `DisplayPostProcessing`. | `src/rendering/compositor_thread.cpp:146-168` | `VERIFIED` |
| GPU memory management | Half-res (`0.5×`) wallpaper backdrops + `IDXGIDevice3::Trim()` on overview exit + `SetProcessWorkingSetSize(-1, -1)` idle trim. Note: `phase-4.md` / `phase-6.md` flagged an open investigation on 4 MB-step GPU dedicated growth during 47-min churn soaks. | `src/rendering/scene_renderer.cpp:18,720-725`, `src/app/app.cpp:1307-1312` | `VERIFIED` |
| Device-loss recovery | `SceneRenderer::commit()` checks `device_->Commit()` AND `d3d_->GetDeviceRemovedReason()`. On failure, `CompositorThread::rebuildScene()` clears parked/kept caches, re-initializes `SceneRenderer`, rebuilds backdrops/strip/cards/labels. Covered by `scene_and_cards_come_back_after_a_lost_gpu_device` integration test (simulated). **Caveat:** `rebuildScene()` has no retry cap/backoff if device loss persists every frame! | `src/rendering/scene_renderer.cpp:731-736`, `src/rendering/compositor_thread.cpp:228-247,674-677` | `VERIFIED` |

### 2.4 Mission Control Lifecycle & Safe Suppression Boundaries (`A-02`, `MC-01`–`MC-02`)

Verified exact transition path in `src/app/app.cpp` and `src/rendering/compositor_thread.cpp`:

```text
[Trigger: WM_HOTKEY / Tray NIN_SELECT / --show / second instance]
  │
  ▼
App::open(keepSlots)  [UI Thread, src/app/app.cpp:823-858]
  ├── Guard: if (state_ == Open || state_ == Opening) return;
  ├── Capture previous_ = GetForegroundWindow() (when Idle)
  ├── wm_.enumerate(rules_) + plan()
  ├── ──► [SAFE HOOK POINT A: Acquire overview suppression token & hide Effects overlay]
  │       (BEFORE SetWindowPos(SWP_SHOWWINDOW) so Effects never appear on frame 0)
  ├── SetWindowPos(overlay_, HWND_TOPMOST, ..., SWP_SHOWWINDOW)
  ├── SetForegroundWindow(overlay_)
  ├── comp_.enter(cards, backdrops, strip, !systemAnimationsOn(), bareAreas)
  ├── state_ = State::Opening
  └── hookWindowEvents()
        │
        ▼ (CompositorThread finishes Enter transition)
  CompositorThread::kMsgEnterDone  [src/app/app.cpp:1218-1226]
  └── state_ = State::Open
        │
        ▼ (User clicks card/background, presses Esc/Enter, gestures, or WM_DISPLAYCHANGE/resume)
  App::close(selected, reason, fromGesture)  [src/app/app.cpp:860-886]
  ├── Guard: if (state_ == Idle || state_ == Closing) return;
  ├── state_ = State::Closing  (Note: gesture can interrupt Closing back into open(true)!)
  ├── unhookWindowEvents()
  ├── Activate non-minimized selected window
  └── comp_.exit(selected, fromGesture)
        │
        ▼ (CompositorThread finishes Exit, parks labels, keeps visuals, trims GPU)
  CompositorThread::kMsgExitDone  [src/app/app.cpp:1227-1248]
  ├── Guard: if (state_ != State::Closing) return 0;  (handles reopen mid-exit!)
  ├── Restore minimized selected window if iconic
  ├── ShowWindow(overlay_, SW_HIDE)
  ├── state_ = State::Idle
  ├── Handle rebuildPending_ / hook_.reinstall() / trimWorkingSet()
  └── ──► [SAFE HOOK POINT B: Release overview suppression token (with generation check)]
          (AFTER ShowWindow(SW_HIDE) & rebuildPending_ complete, ONLY if state_ == Idle)
```

**Critical edge case verified in source (`app.cpp:899-902, 1228`):** A vertical scroll gesture during `State::Closing` can call `open(true)` mid-exit, transitioning `Closing → Opening` and invalidating any pending `kMsgExitDone`. Therefore, the Effects overview suppression handshake **MUST** use a monotonic generation token (matching `MC-02`), releasing suppression only when `state_ == State::Idle` and no newer open generation was started.

### 2.5 Settings, Persistence, UI & Accessibility (`A-05`)

| Area | Verified Implementation | File / Symbol Evidence | Status |
|---|---|---|---|
| Config files | 1. `%LOCALAPPDATA%\MissionControl\config.json` (read-only at startup; strict parse; any error rejects entire file and falls back to defaults; no writer).<br>2. `%LOCALAPPDATA%\MissionControl\apps.json` (read/write by Tray & Settings UI; written atomically via `apps.json.tmp` + `MoveFileExW(..., MOVEFILE_REPLACE_EXISTING)`). | `src/app/app.cpp:329-361,383-397`, `src/config/animation_config.cpp:187-267` | `VERIFIED` |
| JSON Parser | Custom pure C++20 RFC 8259 parser (`mc::json::parse`, ~200 LOC, depth limit 64, duplicate-key rejection, UTF-8 + surrogate pairs, `line:col` errors). No general JSON serializer — `toJson(RegistryData)` hand-formats JSON. **No input byte-size cap enforced in `json::parse` yet** (needed per `STD-02` / `SEC-01`). | `src/config/json.cpp:16-204`, `src/window/app_registry.cpp` | `VERIFIED` |
| Schema & Migration | `config.json` checks `$schemaVersion == 1`. `apps.json` has no schema version field yet. Neither file implements version migration or `.bak` backup yet. | `src/config/animation_config.cpp:197-198`, `src/window/app_registry.cpp` | `VERIFIED` |
| Settings UI | Native Win32 dialog-like overlapped window (`MCSettingsWindow`, Common Controls v6: `WC_TABCONTROLW`, `WC_LISTVIEWW`, standard buttons/checkboxes/radios, multiline read-only details `EDIT`), DPI-scaled via `GetDpiForWindow` + `SystemParametersInfoForDpi(SPI_GETNONCLIENTMETRICS)`, keyboard navigation via `IsDialogMessageW` (`preTranslate`). Decoupled from engine via `SettingsHost` callbacks. Currently scoped specifically to Traffic Lights ("Mission Control - Traffic lights"). | `src/app/settings_window.h`, `src/app/settings_window.cpp:56-180` | `VERIFIED` |
| System Tray & Autostart | `Tray` (`NOTIFYICON_VERSION_4`, `TaskbarCreated` re-add, context menu in `App::showTrayMenu`). `autostart` writes/deletes `HKCU\...\Run\MissionControl` only on explicit user action and respects Windows `StartupApproved\Run` without modifying it. | `src/app/tray.cpp`, `src/app/app.cpp:967-1044`, `src/app/autostart.cpp:28-56` | `VERIFIED` |
| Accessibility | Queries `SPI_GETCLIENTAREAANIMATION` (`systemAnimationsOn()`) on every overview open and every traffic-light/tiling animation start (Reduced Motion converts card motion to fades and dot/menu animations to immediate jumps). Full keyboard navigation in overview (`Arrows`, `Enter`, `Esc`, `Space`, `1-9`, `Ctrl+Arrows`, `Ctrl+N`) and Settings (`Tab`, `Esc`). | `src/app/edge_poc.cpp:24-28`, `src/app/app.cpp:852,1070-1100`, `src/app/settings_window.cpp:89` | `VERIFIED` |

---

## 3. Documentation vs. Source Code Discrepancies (`VERIFIED`)

Cross-checking existing docs against commit `f17658c` revealed the following factual drifts (recorded here; existing docs were NOT altered out of scope):

1. **`docs/docs-effects/*` vs. actual stack:** The Effects specification tentatively assumed Rust/GPUI/Cargo (`02-ARCHITECTURE-AUDIT.md`, `04-RENDERING-SPECIFICATION.md`, `20-SECURITY-AND-PRIVACY.md`). The actual codebase is **100% C++20 / MSVC / Win32 / D3D11 / D2D1 / DirectComposition** (`CMakeLists.txt`). Per Phase 01 mandatory constraints, Velora Effects MUST be built in C++20 on this stack.
2. **`docs/architecture/system-design.md` vs. v0.8.0 implementation:** `system-design.md:5-6` states idle state holds no previews and uses no GPU memory beyond an empty device. Since ADR-004 and ADR-013, `SceneRenderer` retains wallpaper backdrop surfaces and `CompositorThread` keeps invisible thumbnail visuals (`kept_`) and parked labels (`parked_`) between opens (idle GPU ~33–45 MB total dedicated+shared).
3. **`README.md` internal inconsistency:** `README.md:98` states "The app changes no system settings, registry keys or shortcuts. Win+Tab still opens Task View." This contradicts `README.md:44-46,62-66` and `src/app/autostart.cpp` / `src/app/app.cpp:89-97` (Win+Tab takeover is enabled by default via `WH_KEYBOARD_LL`; autostart writes `HKCU\...\Run\MissionControl` when opted in).
4. **`src/config/animation_config.h:33-36` stale comment:** Still describes `edgePocEnabled` as "only Edge, never other apps", whereas ADR-008 extended it to `listedApps` / `allCompatible` / `verifiedOnly`.
5. **`experiments/electron-titlebar/`:** Exists on disk with `node_modules/` (not tracked in `CMakeLists.txt`, ignored by `.gitignore` or untracked). Per `M-03`, Electron/WebView MUST NOT be used for Velora Effects.

---

## 4. Existing Component Reuse Matrix

| Component | Actual Source File(s) | Class / Function / Symbol | Existing Capabilities | Missing Capabilities | Reusability Assessment | Required Changes | Performance Implications | Integration Risks |
|---|---|---|---|---|---|---|---|---|
| **Core Geometry** | `src/core/geometry.h` | `mc::Rect`, `lerp`, `scaled` | Pure double-precision physical-pixel rect, `contains`, `intersects`. | Interval math, 2D vector, AABB sweep, integer/float rect helpers. | **REUSE AS-IS** | Keep `geometry.h` intact; add pure effects math header (`src/effects/math.h`) using `mc::Rect`. | Zero overhead. | None. |
| **Windows Build Helper** | `src/core/windows_build.h` | `mc::windowsBuild()` | Cached `RtlGetVersion` build query (bypasses manifest version lie). | None. | **REUSE AS-IS** | None. | One-time call. | None. |
| **Animation Primitives** | `src/animation/animation.*` | `mc::anim::CubicBezier`, `Spring`, `AnimatedValue` | Closed-form easing & springs, pure C++20, unit-tested. | Fixed-step physics integration (`06-PHYSICS-ENGINE.md`) is separate from UI springs. | **REUSE FOR UI/FADES** | Use `mc::anim` for effect preset fade-in/out, overlay transitions, and UI chrome; build separate pure fixed-step physics for particles/surfaces. | Negligible. | Do not conflate particle physics with `mc::anim` chrome curves. |
| **JSON Parser & Config Validation** | `src/config/json.*`, `src/config/animation_config.*` | `mc::json::parse`, `mc::json::Value`, `loadAnimationConfig` | Strict RFC 8259 parser, `line:col` errors, key-path validation, duplicate-key rejection. | Max input byte cap (256 KiB), configurable max depth (16 for presets), general JSON writer, schema migration + backup. | **REUSE & EXTEND** | Add bounded size/depth options to `json::parse` (preserving existing signature defaults); store Effects config in a separate file (`effects.json` + `presets/`) or separate validated namespace so existing `config.json` stays 100% compatible (`M-19`). | Parse-only at startup / settings save; zero runtime cost. | Changing `config.json` strict root allow-list carelessly could reject existing configs; separate `effects.json` eliminates cross-corruption risk. |
| **Atomic File Persistence & App Registry** | `src/app/app.cpp`, `src/window/app_registry.*`, `src/window/compat_engine.*` | `saveUserApps`, `RegistryData`, `isSystemShellProcess`, `lowerExe` | Atomic `.tmp` + `MoveFileExW` write, exe normalization, system shell process exclusion list. | Backup-before-migrate, Effects-specific exclusion list (cannot silently share Traffic Lights opt-in semantics). | **REUSE PATTERN & HELPERS** | Extract shared atomic-write utility and reuse `isSystemShellProcess` / `lowerExe`; keep Effects exclusions independent of Traffic Lights rules. | Zero hot-path cost. | Coupling Traffic Lights exclusions to Effects exclusions would surprise users. |
| **Logging & Diagnostics** | `src/diagnostics/log.*`, `src/diagnostics/present_stats.*` | `mc::log::write/check/lastError/directory`, `mc::PresentStats` | Thread-safe log file + `OutputDebugString`, DWM present statistics for benchmarks. | Per-subsystem rate-limiting / log size cap (`M-08`), Effects aggregate metrics struct. | **REUSE & EXTEND** | Reuse `mc::log`; add bounded error throttling for Effects render/event loops so faults never flood `mc.log`. Reuse `PresentStats` in Effects benchmarks. | Logging has a mutex + `fflush` per line: **never call in per-frame or per-particle hot loops**. | Unthrottled logging in a 60–240 Hz loop would cause severe I/O stalls. |
| **Window Enumeration & Monitor/DPI** | `src/window/window_manager.*`, `src/window/window_filter.*` | `WindowManager::enumerate`, `WindowInfo`, `WindowFacts`, `includeWindow` | Top-to-bottom `EnumWindows`, `DWMWA_EXTENDED_FRAME_BOUNDS`, `DWMWA_CLOAKED`, `IVirtualDesktopManager`, monitor `rcWork`/`rcMonitor`, `GetDpiForMonitor`. | Fast geometry-only snapshot (no `GetWindowTextW` / `WM_GETICON`), taskbar rects, `(HWND, generation)` ID, fullscreen/occluder flags, live incremental WinEvent updates. | **ADAPT / SHARE LOW-LEVEL HELPERS (DO NOT CALL `enumerate()` HOT)** | Build an `EffectsWindowTracker` (enabled ONLY when Effects are active) that reuses `DWMWA_EXTENDED_FRAME_BOUNDS` / `DWMWA_CLOAKED` / `IVirtualDesktopManager` patterns without fetching titles or icons (`M-06`), avoiding synchronous `SendMessageTimeout(WM_GETICON)` on foreign windows. | Avoiding `WM_GETICON` removes 20 ms hung-window stalls from Effects tracking. | Mutating `WindowManager::enumerate` risks regressing overview latency or filtering (`M-01`). |
| **Virtual Desktop State & Notifications** | `src/desktop/virtual_desktop_provider.*`, `src/desktop/desktop_state.*` | `VirtualDesktopProvider`, `DesktopState`, `DesktopId` | Event-driven `RegNotifyChangeKeyValue` change signal, desktop list & current GUID read. | Direct observer/callback fan-out to Effects when desktop switches while overview is idle. | **REUSE DIRECTLY** | In `App::onDesktopChanged()`, forward desktop-change notification (with current `DesktopId` or unknown flag) to `EffectsManager`. Zero extra registry handles or watchers! | Zero added idle overhead (already armed in `App::run`). | `App::onDesktopChanged()` runs on UI thread; forward async non-blocking signal only (`M-09`). |
| **Accessibility / Reduced Motion** | `src/app/edge_poc.cpp` | `mc::systemAnimationsOn()` | Live `SPI_GETCLIENTAREAANIMATION` check. | High-contrast / Focus Assist / battery saver queries. | **REUSE & MOVE TO CORE HELPER** | Reuse `systemAnimationsOn()`; add `GetSystemPowerStatus` and `SHQueryUserNotificationState` in Effects session/policy monitor. | Microseconds on state change. | None. |
| **Overview Lifecycle & App Host** | `src/app/app.*`, `src/app/tray.*` | `App::open`, `App::close`, `kMsgExitDone`, `App::onMessage`, `Tray` | Exact overview state transitions, `WM_DISPLAYCHANGE`, `WM_DPICHANGED`, `WM_POWERBROADCAST`, `TaskbarCreated`, tray menu. | `WTSRegisterSessionNotification` (lock/unlock), Effects suppression token hooks, tray quick-toggle. | **EXTEND NARROWLY** | Add narrow `EffectsHost` lifecycle hooks at `App::open`, `kMsgExitDone`, `WM_DISPLAYCHANGE`, `WM_DPICHANGED`, `WM_POWERBROADCAST`, `WM_WTSSESSION_CHANGE`, and `WM_DESTROY`. | Zero cost when Effects disabled (`M-08`). | Must NEVER block UI thread or `App::open` waiting on Effects GPU work (`M-09`, `MC-02`). |
| **CompositorThread & SceneRenderer** | `src/rendering/compositor_thread.*`, `src/rendering/scene_renderer.*` | `CompositorThread`, `SceneRenderer` | Owns overview D3D11/D2D1/DComp device, MMCSS frame loop, wallpaper & thumbnail visuals. | Independent per-monitor click-through swapchain/DComp rendering, continuous 30/60/120 Hz particle rendering, sprite batching, independent fault isolation. | **DO NOT SHARE RENDER LOOP OR D3D DEVICE** | Keep `CompositorThread` / `SceneRenderer` 100% dedicated to Mission Control overview. Give Effects its own isolated D3D11/DComp device, thread, and overlay window(s) (created lazily ONLY when enabled). | Prevents Effects GPU/CPU work or device loss from ever stalling or breaking Mission Control (`M-01`, `M-09`, `G13`). | Sharing `CompositorThread` would violate "No idle work" for overview, risk MMCSS contention, and couple Effects crashes/device-loss to Mission Control. |
| **EdgeOverlays (`edge_poc.cpp`)** | `src/app/edge_poc.*` | `EdgeOverlays`, `EdgePoc` | Per-PID WinEvent hooks, process-exit waits, owned layered windows. | Designed for per-window caption patches (`WM_NCHITTEST` probe, `UpdateLayeredWindow`). | **DO NOT COUPLE; REUSE PATTERNS ONLY** | Reuse the proven per-PID / coalesced WinEvent pattern where appropriate, but keep `EffectsWindowTracker` completely independent of `EdgeOverlays` (which is off by default). | Avoids unnecessary `WM_NCHITTEST` probes or caption-strip overhead. | Coupling would break when Traffic Lights are disabled. |
| **SettingsWindow** | `src/app/settings_window.*` | `SettingsWindow`, `SettingsHost` | Native Win32 DPI-aware tabbed window, `IsDialogMessageW` keyboard navigation. | Currently hardcoded to 4 Traffic Lights tabs (`General`, `Applications`, `Custom`, `Excluded`). | **EXTEND OR PARALLEL NATIVE WINDOW** | Either add an Effects settings section/window using the exact same native Win32 Common Controls / DPI-aware pattern (or unified multi-page settings window in a later phase). | Zero runtime cost when closed. | Must preserve existing Traffic Lights tabs and UX unchanged (`M-01`). |

---

## 5. Audit Evidence Register (`02-ARCHITECTURE-AUDIT.md` Format)

| Area | Actual File / Symbol | Observation | Evidence / Command | Status | Reuse / Decision | Risk |
|---|---|---|---|---|---|---|
| Build & Toolchain | `CMakeLists.txt`, `scripts/build.ps1` | C++20, MSVC 14.50, CMake 4.2, Ninja, static CRT, zero external deps. Clean build passes in 0.4 s. | `.\scripts\build.ps1` (exit 0) | `VERIFIED` / `PASS` | Keep C++20/CMake/Ninja stack; reject Rust/Electron. | Low |
| Unit Tests | `tests/unit_tests.cpp`, `mc_core` | 92 pure C++20 unit tests (`<windows.h>`-free). All pass. | `.\build\Release\unit_tests.exe` (`92 tests, 0 failed checks`) | `VERIFIED` / `PASS` | Put Effects pure math/physics/collision/config/rules in `mc_core` (or `mc_effects_core`) with unit tests. | Low |
| Overview Lifecycle | `src/app/app.cpp:823-886,1218-1248` | Clean 4-state FSM (`Idle`/`Opening`/`Open`/`Closing`); gesture can reopen during `Closing`. | Static inspection of `app.cpp` | `VERIFIED` | Hook suppression before `ShowWindow` in `open()`, release after `SW_HIDE` in `kMsgExitDone` with generation token. | Medium (reopen race if no generation token) |
| Overview Renderer | `src/rendering/compositor_thread.cpp`, `scene_renderer.cpp` | Dedicated MMCSS thread owns D3D11/D2D1/DComp & thumbnails; blocks on `wake_` when idle. | Static inspection + `AGENTS.md` thread-ownership rule | `VERIFIED` | Do NOT share render thread or D3D device with Effects. | High if shared (contention & fault coupling) |
| Device-Loss Handling | `src/rendering/compositor_thread.cpp:228-247,674-677` | `SceneRenderer::commit()` detects `GetDeviceRemovedReason()`; `rebuildScene()` rebuilds immediately without retry cap. | Static inspection | `VERIFIED` | Effects renderer MUST add capped retry/backoff and fault-to-disabled state (`REN-04`). | Medium |
| Virtual Desktops | `src/desktop/virtual_desktop_provider.cpp`, `src/window/window_manager.cpp:51-55` | `RegNotifyChangeKeyValue` + `IVirtualDesktopManager::IsWindowOnCurrentVirtualDesktop`. | Static inspection | `VERIFIED` | Reuse `VirtualDesktopProvider` notifications in `App::onDesktopChanged()`. | Low (undocumented reg key already has graceful fallback) |
| Window Tracking | `src/window/window_manager.cpp`, `src/app/edge_poc.cpp` | `WindowManager` fetches titles/icons on-demand; `EdgeOverlays` uses WinEvent hooks only when enabled. | Static inspection | `VERIFIED` | Build geometry-only `EffectsWindowTracker` active only when Effects run; never fetch titles/icons. | Medium (WinEvent burst throttling needed) |
| Config & Persistence | `src/config/json.cpp`, `src/config/animation_config.cpp`, `src/app/app.cpp:348-361` | Strict RFC 8259 parser; atomic write in `saveUserApps()`. No input size cap in `json::parse`. | Static inspection | `VERIFIED` | Add size/depth cap to `json::parse`; use separate `effects.json` + atomic write + backup. | Low |
| Privacy & Security | `resources/app.manifest`, `src/app/app.cpp:830-834`, `src/app/edge_poc.cpp:143-151` | Runs `asInvoker`; no injection/drivers. Note: `App::open()` logs open window titles to `mc.log` (existing overview diagnostics). | Static inspection | `VERIFIED` | Effects MUST NOT log window titles, exe paths of arbitrary activity, or raw pointer history (`M-06`, `SEC-02`). | Medium (policy discipline) |

---

## 6. Security, Privacy & Containment Review (`20-SECURITY-AND-PRIVACY.md`)

### 6.1 Verified Existing Trust Boundaries

1. **Privilege & Manifest (`VERIFIED`):** `resources/app.manifest:19` sets `asInvoker`, `uiAccess="false"`. No elevation, no drivers, no DLL injection, no Explorer patching.
2. **Existing Undocumented Surfaces (`VERIFIED`):** Only two version-gated/read-only surfaces exist in Mission Control:
   - `HKCU\...\Explorer\VirtualDesktops` (read-only, ADR-003).
   - Build-26200-gated internal COM move (`window_mover.cpp`, ADR-010) and `dwmapi` ordinal 147 (`thumbnail.cpp`, ADR-011).
   - **Binding rule for Effects (`M-03`):** Velora Effects MUST NOT add any new undocumented APIs, shell COM interfaces, or hooks into foreign processes.
3. **Existing Logging Behavior (`VERIFIED`):** `App::open()` (`src/app/app.cpp:830-834`) logs window titles to `%LOCALAPPDATA%\MissionControl\mc.log`. Velora Effects MUST NOT replicate this; Effects logs MUST contain only aggregate counters, sanitized error codes, and numeric geometry diagnostics (`SEC-02`).

### 6.2 Effects-Specific Security & Privacy Risks to Mitigate in Phases 02–14

| Threat | Severity (Design Risk) | Mitigation Required Before Shipping |
|---|---|---|
| Input blocking or focus theft by transparent overlay | **High** | Enforce `WS_EX_TRANSPARENT | WS_EX_LAYERED | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW | WS_EX_NOREDIRECTIONBITMAP` (validate exact DComp + `WS_EX_TRANSPARENT` behavior in Phase 02 POC), `WM_NCHITTEST → HTTRANSPARENT`, `WM_MOUSEACTIVATE → MA_NOACTIVATE`; cross-process input tests (`T02`, `T03`). |
| Painting over UAC / Secure Desktop / Lock screen / Fullscreen protected content | **High** | Normal-user desktop automatically excludes Secure Desktop (Winlogon); explicitly subscribe to `WTSRegisterSessionNotification` (hide immediately on `WTS_SESSION_LOCK`), `SHQueryUserNotificationState` (hide on fullscreen/presentation), and app exclusions (`M-11`, `M-14`). |
| Stale HWND reuse inheriting deposits or painting ghosts | **Medium** | Track logical `(HWND, generation)` IDs; invalidate on `EVENT_OBJECT_DESTROY`, `EVENT_OBJECT_HIDE`, `EVENT_OBJECT_CLOAKED`, `IsWindow()` check, and snapshot revision check (`COL-04`, `SEC-01`). |
| Malformed preset JSON / zip-bomb texture / path traversal (Phase 14 Studio) | **High** | Enforce <=256 KiB JSON size cap, <=16 nesting depth, strict schema allow-list, no script/shader fields, checked `w * h * 4` byte cap on WIC decode, content-ID managed storage only (`STD-02`, `STD-03`). |
| Same-process crash taking down Mission Control overview | **Medium** | Initial architecture uses isolated thread + isolated D3D11/DComp device + strict defensive bounds/finite checks + `try/catch` at Effects boundary (`M-01`, `G13`). Note honest limitation (`SEC-04`): an unhandled native access violation (SEH) in-process still terminates the process (Win+Tab safely returns to Windows Task View via `WH_KEYBOARD_LL` teardown). If Phase 02/03 stress testing shows driver-level crash risk, evaluate an out-of-process native worker with user-scoped IPC (`ARC-04`, `MC-03`). |
| Unsolicited network traffic or input logging | **High** | Zero network code in Phases 02–11; optional weather (Phase 12) strictly opt-in, coarse region, HTTPS, cached with TTL (`DYN-03`). Cursor effects (Phase 11) use ephemeral frame-sampled positions / non-blocking observers with zero disk persistence and immediate clear on lock/disable (`SEC-02`). |
