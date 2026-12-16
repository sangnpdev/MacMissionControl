# ADR-013: Previews kept between opens, and no second copy of a flying window

- Status: Accepted (`src/rendering/compositor_thread.cpp`, `src/rendering/scene_renderer.cpp`, `src/preview/thumbnail.cpp`)
- Date: 2026-12-16
- Extends: ADR-011 (composition visuals), ADR-012 (no late frames)
- Corrects: ADR-012, which said the 46 ms gap while opening could not be fixed from here

## Context

With the windows of a normal working session, DWM still dropped about 5 % of the frames while opening and closing, and now and
then showed nothing for 46 ms. Our own frame loop was on time, so the cause had to be what we ask DWM to do.

The benchmark now also records *when* the longest gap ended (`present_gap_at_ms`). Nearly all gaps of more than 10 ms ended 40 to
56 ms after the cards started to move. They looked random only because not every open had one.

There was also a visible difference from macOS: the real windows stayed in their old places under the backdrop while it faded
in, so every window was seen twice until then.

## Decision

1. **Keep the previews.** When the overview closes, its thumbnail visuals stay, invisible, and the next open uses them again. A preview
   is created again if its window was resized, or if the size DWM reports for it changed. Previews that the next open does not use are
   released. Plain DWM thumbnails (the fallback) are not kept.
2. **Opacity goes on the pictures, not on their layer.** A fading group makes DWM blend it in a texture as large as all
   screens, every frame. The backdrop sets the opacity of each picture, the strip uses `DCOMPOSITION_OPACITY_MODE_MULTIPLY`, and
   pictures with opacity 0 are hidden.
3. **The wallpaper hides the real windows while their cards fly.** An opaque, undimmed copy of the wallpaper is shown below the fading
   backdrop, in the work area of each monitor. It appears at once, because the cards then cover their windows. On the way back it
   fades out in 90 ms when every card is within 12 px of its window, which also brings the window shadows back softly.
   - Outside the work area (taskbar, menu bars) everything fades as before.
   - Not used for App Exposé, where the windows of other apps have no card, nor with reduced motion, where cards do not move.
4. While switching desktops the old backdrop stays opaque under the new one, so the real windows do not shine through.

## Evidence

Release, 240 Hz + 120 Hz monitors, Radeon 780M, build 26200, 17 ordinary application windows. "Shown" is the share of refreshes with a
new frame. Raw data: `benchmarks/results/kept-previews/`.

Previous version and this one, alternating, six runs of ten cycles each (`interleaved/`):

| | Before | After |
|---|---|---|
| Shown, opening | 96.1 % | 99.2 % |
| Shown, closing | 94.0 % | 97.9 % |
| Longest gap | 108 ms | 12.5 ms |
| Opens with a gap over 10 ms, first cycle excluded | 8 of 54 | 0 of 54 |
| Command to first frame, average / worst, first cycle excluded | 36.0 / 127.5 ms | 8.2 / 12.7 ms |

`benchmarks/run-phase1.ps1 -Counts 5,10,20 -RealWindows`, one run each (`before/`, `after/`), opening and closing together:

| Windows | Shown, before | Shown, after | Longest gap, before | Longest gap, after | First frame, before | First frame, after |
|---|---|---|---|---|---|---|
| 5 | 98.7 % | 99.7 % | 8.3 ms | 12.5 ms | 9.3 ms | 6.5 ms |
| 10 | 99.3 % | 99.8 % | 8.3 ms | 8.3 ms | 14.5 ms | 7.9 ms |
| 20 | 95.3 % | 99.9 % | 8.3 ms | 8.3 ms | 27.2 ms | 8.2 ms |
| 17, real | 92.9 % | 98.8 % | 25.0 ms | 20.8 ms | 20.3 ms | 8.1 ms |

- Results over real windows depend on what those programs are doing. Only compare numbers from alternating runs.
- Shared GPU memory of the app is about 8 to 10 MB higher, mostly for the second wallpaper picture.
- After one open and close the app used no CPU in 20 s, as before, and the CPU use of DWM was in the same range (21 to 27 % of one core
  on this desktop, with either version).

## Limits

- The first open after the app starts, and windows that are new since the last open, still create their previews. A gap of 10 to
  15 ms is common there.
- Desktop icons and widgets disappear at once instead of fading, and return in the last 90 ms. So do windows without a card, such as small tool windows.
- A live wallpaper, or one that is not set to "Fill", does not match the picture we show. It was the same for the backdrop before.

## Alternatives

| Option | Why not |
|---|---|
| Live thumbnail of the desktop window, with icons and widgets | Measured: about one percentage point fewer frames shown, in every variant tried. |
| Wait until DWM has taken in new thumbnails | Works, but a wait long enough (25 ms) made the first frame about 33 ms later. |
| An opaque backdrop from the first frame on | The screen darkens with a visible jump. |

## Tests

`kept_previews_follow_their_window` (unchanged, resized, minimized and restored, hidden and shown) and
`wallpaper_hides_the_windows_while_their_cards_fly` (integration).
