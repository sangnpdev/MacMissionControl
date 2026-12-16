# ADR-010: Moving a window to another desktop

- Status: Proposed (the probe works; nothing is in the app yet)
- Date: 2026-12-16
- Extends: ADR-003, which left internal COM open "behind a build allow-list" for needs that shortcuts cannot cover

## Context

On macOS a window can be dragged onto a desktop in the strip. Windows has no public way to do that for another
process's window: `IVirtualDesktopManager::MoveWindowToDesktop` returned `0x80070005` (access denied) in the probe, and
there is no keyboard shortcut for it. The shell's internal interfaces can do it, but a changed vtable calls a different
method inside Explorer instead of failing.

## Decision

Use internal COM for this one operation, in its own provider, behind the checks below. Everything else (list, switch,
create, remove) stays on the mechanisms of ADR-003.

Called, and nothing more:

| Interface (IID) | Methods | Changes state |
|---|---|---|
| Desktop manager `53F5CA0B-158F-4124-900C-057158060B27` | `GetCount`, `GetCurrentDesktop`, `FindDesktop`, `CanViewMoveDesktops` | no |
| same | `MoveViewToDesktop` | **yes, the only one** |
| Desktop `3F07F4BE-B107-441A-AF0F-39D82529072C` | `GetId` | no |
| View collection `1841C6D7-4F9D-42C0-AF41-8747538F10E5` | `GetViewForHwnd` | no |

Two independent open-source projects (MScholtes/VirtualDesktop, Ciantic/VirtualDesktopAccessor) agree on these IIDs and
on the slot order. Other slots are declared only as placeholders.

### Checks, in order

1. **Allow-list**: build 26200 only. Another build is added only after the probe passes on it. Same-build updates are
   not listed one by one, so checks 2 to 4 have to catch a change made by an update.
2. **Interfaces**: `QueryService` must return all of them. Microsoft has changed the IIDs before; that fails here, cleanly.
3. **Canary, before every move, read-only**: `GetCount`, `GetCurrentDesktop` and `FindDesktop` must match the registry
   state of ADR-003. A shift in the slots they cover shows up here. It is strong evidence, not proof:
   `MoveViewToDesktop` itself sits between two checked slots and cannot be tried without moving something.
4. **Confirmation after the move**: the public `IVirtualDesktopManager::GetWindowDesktopId` must report the target.
   Success codes are not enough: users of these interfaces have reported calls that return without doing anything.

Any failure: log it, spring the card back, and turn the feature off until the app restarts. There is no other way to move
the window, so the fallback is that dragging onto a desktop is not offered. The rest of the overview is not affected.

### Rules for the app

- Get the interfaces for each drop and release them afterwards. No cached pointers, so an Explorer restart needs no handling.
- Call from a short-lived worker thread, not the UI thread. These are calls into Explorer: if it hangs, a topmost
  full-screen overlay must still close. After 1 s without an answer, treat it as a failure.
- One move at a time.
- Never call the internal switch functions. The Explorer freezes reported for these interfaces were traced to
  simultaneous animated switches.
- Off switch in the config: `integration.moveBetweenDesktops`.

## Evidence

`experiments/desktop-move/desktop_move_probe.cpp`, one run on build 26200.9457, with three windows of a separate process:

| Case | To the other desktop | Back | Window state kept |
|---|---|---|---|
| Normal | works | works | yes |
| Minimized | works | works | yes |
| Maximized | works | works | yes |

- The user stayed on their desktop during each move, and Explorer did not restart.
- The call took 0.7 to 1.1 ms and the new desktop was visible through the public API within 0.4 ms. This is probe output
  from six moves, not a benchmark.
- A dead `HWND` is refused with `0x8002802B`.

```powershell
build\Release\desktop_move_probe.exe                                        # read-only
build\Release\desktop_move_probe.exe --move build\Release\mc_testwin.exe    # changes the session for ~15 s
```

## Not tested yet

- Elevated windows, UWP / packaged apps, windows with owned dialogs, windows pinned to all desktops.
- Moving while the overview is open, and more than one monitor.
- Any Windows build other than 26200.9457.

## Alternatives

| Option | Why not |
|---|---|
| `winvd` / `VirtualDesktopAccessor.dll` | A Rust DLL that covers far more of the internal interfaces than one move needs, without our canary. |
| Code injected into each app, so it calls the public API on its own window | Injection into other processes; worse than one checked call. |
| Drive Windows Task View with synthetic input | Visible, slow and fragile. |
| Not having the feature | Safest, and what every build outside the allow-list gets. |
