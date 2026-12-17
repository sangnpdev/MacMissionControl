# 04 — GPU rendering and transparent overlay

**PROPOSED candidates:** Rust native, Win32 windows, DWM geometry, Direct2D for 2D rendering, Direct3D 11 (or existing compatible backend), DXGI, DirectComposition for alpha composition. D3D12/HLSL only if justified; GPUI is a settings candidate, not a mandatory overlay backend. Validate actual API requirements on supported Windows builds using official docs and POC.

## REN-01: Overlay contract

Use supported non-activating, click-through overlay target(s); candidate extended styles and hit-testing must be tested across process boundaries and input methods, not assumed sufficient. Exclude overlay handles from tracker. Do not alter target windows or their Z-order. Clear with transparent alpha; use the verified composition alpha convention (premultiplied where applicable), correct blend equations and color handling. No fake solid black background, clipping artifacts, focus loss, taskbar entry or Alt-Tab entry. Do not bypass special desktops, protected surfaces or exclusive fullscreen. Hide during UAC/lock or when session eligibility unknown.

## REN-02: Coordinates and layers

Use a documented coordinate contract (proposed physical virtual screen pixels, origins may be negative; user dimensions in DIPs converted per monitor). Normalize bounds from Win32/DWM only with known awareness context; avoid mixing virtualized and physical bounds. Target per monitor is a candidate allowing clipping, DPI and refresh isolation. Recreate/resize targets on display change; skip invalid sizes. Avoid duplicate particles on seams. Render order: environmental particles at permitted depth; deposits/entity visuals clipped by visible surface masks; optional motion/cursor layer; UI remains readable. A single topmost plane can incorrectly paint behind-window deposits in front of foreground windows: compute explicit occlusion and mask or suppress. Do not use capture to recover window shapes.

## REN-03: Pipeline

Batch sprites by atlas/blend state; use bounded reusable vertex/instance buffers, texture atlas with padding and mip policy where appropriate. Draw snow banks via bounded geometry/heightfield, water via stylized alpha sprites and frost/plant via bounded meshes. Do not sample other apps' pixels to simulate refraction. Glow should use small bounded kernel or sprite, not mandatory fullscreen multipass. Use frame pacing with waitable/event-based scheduling where supported, no busy loops. Avoid per-particle draw calls/allocation and synchronous GPU readback. Update only needed geometry/regions if backend permits; measure before adding complexity.

## REN-04: Recovery and resource ownership

Handle resize, topology change, device removed/reset, present failure, unsupported format and occluded/suspended target. Stop drawing and hide affected plane; release device-dependent assets in ownership order, revalidate scene, then recreate with capped retry/backoff. Never block overview thread with device rebuild. On repeated failure present disabled status, preserve settings and allow manual retry. No stale frame after disable/session lock.

## REN-05: POC matrix

Build an isolated native experiment before merging:
1. Alpha composition on light/dark apps; inspect for black borders and incorrect alpha.
2. Click, drag, scroll, right-click, touch/pen where supported, Alt-Tab, hotkeys, text selection through overlay across processes. Verify focus unchanged.
3. Track moving/resizing windows, overlapping edges, taskbar and excluded app. Compare actual visible bounds against expected.
4. Multi-monitor including negative origin, mixed DPI, rotation, hot unplug; verify seams and mapping.
5. Enter/exit overview; lock/unlock, sleep/resume, fullscreen and GPU failure simulation.
6. Measure compositor/GPU/CPU impact compared to baseline, check no lingering handles on destroy.

Record video/screenshots only of authorized test fixtures, logs and environment metadata. If no supported way meets occlusion/input/visibility requirements, gate dependent effects; do not ship a misleading overlay. See 07, 19, 21–23.

