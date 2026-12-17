# 19 — Mission Control integration

This integration is mandatory before shipping enabled effects. No source tree inspected; do not assume actual overview states, event names or renderer shareability.

## MC-01: Existing behavior preservation

Discover real transitions in 02. Add narrow adapter at verified lifecycle boundaries, no new global hook solely to infer overview if native events exist. Existing hotkeys/gestures, keyboard/mouse focus, thumbnails, animations, selection, close, virtual desktops, window arrangement and settings must work unchanged. Do not render effects onto thumbnails in initial scope. No capture added for effects even if overview already uses permitted thumbnails.

## MC-02: Suppression handshake

| Overview state | Effect action |
|---|---|
| Closed | Running only if eligible |
| Opening requested | Acquire overview suppression token, hide overlay before first overview frame |
| Opening animation | no render/present; no GPU stall on overview thread |
| Open | state frozen/capped, no render loop |
| Closing animation | remain hidden |
| Closed confirmed | release overview token; revalidate snapshot/policy, restore only if all blockers clear |
| Interrupted/reopened | generation-token prevents stale close from resuming |
| Overview fails | safe hide until valid state; isolate fault |
| Effects fails | original overview remains available, effects faulted/off |
| User disables while open | no resume; stop resources |

POC must prove a safe bounded visibility barrier compatible with actual UI thread; if suppression cannot be guaranteed, keep overlay disabled while overview available rather than wait indefinitely. Do not block overview on GPU flush. Hide visual target before waiting for simulation cancellation. Maintain independent suspension reasons: overview, lock, desktop unknown, fullscreen, battery, device fault, master off. Resume resets physics clock and requires current geometry; no missed bursts.

## MC-03: Data-sharing boundary

Read-only adapter receives immutable window/monitor snapshots and lifecycle events; effects cannot mutate overview data, select windows, move windows, or call private UI operations. Shared tracker may need minimal additional fields with audited overhead. Avoid duplicate event sources and synchronous locks. If separate worker is chosen for crash isolation, IPC strictly typed and bounded (no arbitrary paths/commands), local only; authenticate/limit endpoint to current user and handle worker termination, evidence cost.

## MC-04: Regression protocol

Before and after on same build profile and machine, compare current feature matrix: overview startup, toggle via configured hotkey, animation latency/frame time, selecting/closing windows, keyboard nav, multi-monitor, virtual desktops, focus restore, app exclusions, settings save, tray exit, sleep/resume. Repeat effect off/on and rapid open/close, lock mid-transition, toggle off mid-transition, device loss, restart, effect fault injection. Verify no overlay flash at transition boundaries, no stale resource draw, no added input lag. Record raw measurements and videos only on authorized fixtures. See 21–23. If regression exceeds approved budget or behavior changes, block merge, rollback or redesign.

