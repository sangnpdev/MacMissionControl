# 07 — Window-aware collision

## COL-01: Scene model

Obtain geometry from existing verified tracker when possible. Candidate fields: logical window ID (HWND + generation), window bounds, visible frame bounds, Z-order rank/group, visibility/minimized/maximized/cloaked status, monitor intersections, current desktop membership, stable window velocity, revision and monotonic timestamp. Taskbar bounds and screen edges are typed synthetic surfaces. Exclude Velora overlay, desktop/shell surfaces except explicit taskbar support, invisible/zero-sized windows, excluded apps and ambiguous targets. Do not require window title or content. Validate handle before use; stale ID cannot inherit prior deposits.

## COL-02: Exposure and occlusion

Build collision segments only for visible edges. Derive exposed intervals by subtracting projections of higher Z-order opaque windows from candidate edge geometry; also calculate deposit footprint visibility (above/around edge) against foreground bounds. Treat uncertain transparency/custom shapes conservatively: exclude unsupported portions rather than paint through unrelated windows. Windows with holes/rounded corners require approximation validated in POC; fallback to trimmed rectangular edge with adequate margin or disable. Do not assume every top edge visible just because HWND is visible. Scope to current desktop and monitor; clip negative/partial offscreen coordinates. App exclusions prevent effect painting inside their protected region even if they are blockers.

## COL-03: Broad/narrow phase

Build spatial grid or interval index per scene revision to query swept particle AABB; update changed surfaces incrementally if profiling supports it. Candidate top segment y=s with x range [l,r]: solve t=(s-y0)/(y1-y0) for crossing in [0,1], compute x(t), expand by collision radius conservatively, require approach direction. For moving surfaces use relative segment motion within step, or conservative sweep; handle discontinuous teleports separately. Test only eligible exposed segments; choose earliest valid hit, ties by visible Z-order then stable ID. Side/bottom collisions opt-in per material (bubbles/hail). Return material response, contact point, local coordinate and ownership ID. Avoid O(particles * windows) fallback on large scenes; bound candidate work and discard visually unimportant particles when budget exceeded.

## COL-04: Lifecycle

| Event | Required response |
|---|---|
| Create | eligible after validated snapshot |
| Move | update bounds and surface-local bindings, velocity smoothed |
| Fast move | material-specific shedding (08) |
| Resize | remap anchored bins by documented policy, clamp/evict excess |
| Minimize/cloak | hide, no new deposits; retain bounded state only temporarily |
| Restore | revalidate generation, desktop and bounds before showing |
| Maximize | recompute; no deposit beyond screen, no invisible ledge |
| Close/reuse | delete state; never transfer to reused HWND |
| Occluded | no render or new deposits on hidden portion |
| Desktop switch | hide until membership fresh; isolate/clear non-current state |
| Taskbar auto-hide/move | refresh geometry and eligibility; no invisible ledge |
| Fullscreen/lock | suppress per safety policy, see 19 |
| Monitor/DPI change | rebuild segmentation and coordinate mapping |

## COL-05: Events and staleness

Coalesce location events to latest snapshot, keep destroy/disable/desktop safety transitions reliable. Define max snapshot age experimentally; candidate 250 ms for valid moving geometry (not a mandated polling interval). On stale/unknown data hide affected overlays or particles requiring collision. Do not busy-poll window APIs each frame. Reconcile at bounded cadence only if event path misses updates. Track revision in simulation/render packet to prevent drawing old deposits after geometry changes.

## POC & tests

Overlapping foreground obscures half of background ledge; no collisions/deposits under foreground, rendered accumulation clipped. Window crosses monitor seam at mixed DPI, minimized then restored, resized to zero, destroyed and HWND reused; no orphan data. Test maximized, auto-hide taskbar, exclusion, virtual desktop switch, elevated/protected/unusual windows with safe skip if uncertain. Property test intervals non-overlapping, finite and in visible bounds; stress many windows and rapid event bursts. See M-10/M-14.

