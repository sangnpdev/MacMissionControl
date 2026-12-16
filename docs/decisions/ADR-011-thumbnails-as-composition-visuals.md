# ADR-011: Window previews as composition visuals

- Status: Accepted (`src/preview/thumbnail.cpp`)
- Date: 2026-12-16
- Changes: ADR-001, which rejected `DwmpCreateSharedThumbnailVisual` but left it open as an optional, version-gated provider

## Context

The overview did not look smooth, although our frame loop ran at the full 240 Hz. DWM's own statistics show why: with
20 windows it displayed only 36 % of the refreshes during the open and close animations. Moving a plain DWM thumbnail
needs one `DwmUpdateThumbnailProperties` call per card per frame, and DWM drops frames under that load. Those positions
are also whole pixels, so slow movement ticks.

`DwmpCreateSharedThumbnailVisual` returns the same live thumbnail as a DirectComposition visual. All cards then move
with one `Commit()`, at sub-pixel positions, together with the labels and the backdrop. It is undocumented: an export of
`dwmapi.dll` without a name (ordinal 147).

## Decision

Use it, with plain DWM thumbnails as the fallback for each card.

1. **Allow-list**: build 26200 only. Add another build only after `experiments/visual-thumbnail` passes on it.
2. **Fallback**: a plain thumbnail is used when the build is not listed, the export is missing, the call fails, or there is
   no composition device.
3. **Off switch**: `"integration": {"compositionThumbnails": false}`.
4. The visuals are in the top layer of the scene, because DWM also draws plain thumbnails above everything. Both kinds
   look and stack the same.
5. A lost D3D device takes the visuals with it. The cards are created again after the scene is rebuilt.
6. A visual does not report that its window is gone; it turns empty. The app already removes such cards on
   `EVENT_OBJECT_DESTROY`.

Two more changes came out of the same measurements:

- **The clock starts after the preparation.** The thumbnails are created and shown exactly over their windows, we wait for
  DWM to take them in (`WaitForCommitCompletion`), and only then the springs start. Before, the first 25 to 37 ms of the
  movement were lost and the cards jumped.
- **The wallpaper is not looked up while opening.** The answer is cached and checked again when the entrance is done. A
  slideshow picture that changed without a notification therefore appears at the end of the entrance.

The crop of the invisible window borders was also wrong: it cut about 14 px from the right and 7 px from the bottom of
each card. `DwmQueryThumbnailSourceSize` reports the size without those borders, while the crop is measured with them.

## Evidence

`benchmarks/run-phase1.ps1`, Release, 10 open/close cycles, 240 Hz + 120 Hz monitors, Radeon 780M, build 26200.9457. Raw data:
`benchmarks/results/smoothness/`. "Shown" is the share of refreshes with a new frame on the busiest display during open
and close, from `DCompositionGetTargetStatistics`. Both columns are the same executable with the switch off and on.

| Windows | Shown, plain | Shown, visuals | Longest gap, plain | Longest gap, visuals | Our work per frame, plain | Our work per frame, visuals |
|---|---|---|---|---|---|---|
| 5 | 68.1 % | 99.1 % | 25.0 ms | 12.5 ms | 0.40 ms | 0.14 ms |
| 10 | 52.9 % | 99.2 % | 29.2 ms | 16.7 ms | 0.71 ms | 0.22 ms |
| 20 | 35.9 % | 99.2 % | 41.7 ms | 12.5 ms | 1.23 ms | 0.33 ms |

- An earlier run of a RelWithDebInfo build, before the crop fix, showed 89.3 % with 20 windows, so expect some variation between runs.
- A plain thumbnail that moves less than a pixel causes no new frame, so part of the difference is sub-pixel movement
  rather than dropped frames.
- The time from the command to the first frame did not change much (20 windows: 24 ms and 26 ms, first cycle excluded).
- In a few of the opens, single frames of our loop still took 7 to 28 ms. That is within the gaps listed above. The cause was not
  traced; the labels are drawn in those frames.

## Not tested

- Any Windows build other than 26200.9457, and other GPUs.
- A lost device while the overview is open.
- Windows that Windows scales itself (not DPI-aware).

## Alternatives

| Option | Why not |
|---|---|
| Windows Graphics Capture | One or more full textures per window, slower to start, capture border. |
| `DwmUpdateThumbnailProperties` less often | Fewer frames is the problem, not the solution. |
| Animations evaluated by DWM (`IDCompositionAnimation`) | A second animation engine; not needed, our loop keeps up. |
