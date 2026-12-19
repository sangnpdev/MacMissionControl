# ADR-018: Frames evaluated on the refresh grid, and previews made before the first open

- Status: Accepted (`CompositorThread::frameTime`, `anim::nextFrameTime`, `Cmd::Warm`, `App::warmUp`)
- Date: 2026-12-20
- Extends: ADR-011, ADR-012, ADR-013

## Context

The overview already showed 99+ % of the refreshes (ADR-013). Two things were left:

1. Each frame was evaluated for the moment the frame loop woke up. That moment varies from frame to frame, while the screen
   shows frames on a fixed grid. A new benchmark column, `pace_err` (`benchmarks/run-phase1.ps1`), measures how far each
   animation time step is from a whole number of refreshes: 0.8 to 4.7 ms at p99. A fast card then moves too far or not
   far enough for the time it is seen.
2. The first open after the app starts had to make every preview and label. With `--bench-delay 5000` (a first open
   after startup has settled, as a user's), 20 windows: previews 7.4 to 8.9 ms, labels 3.7 to 4.5 ms, and DWM took
   19 to 22 ms to take them in, against 5 to 12 ms on later opens.

## Decision

1. **A frame is evaluated for the refresh it will be shown at**: the first refresh more than a tenth of a refresh after
   now, on the grid of DWM's last frame time and composition rate (`IDCompositionDevice::GetFrameStatistics`). The grid is
   asked every frame. If DWM's last frame is more than two refreshes away, or the call fails, the wall clock is used.
   Commands are handled no earlier than the last frame shown.
2. **Once the compositor is ready after startup**, the app makes the previews and labels of the windows that are open
   then, invisible, as a closed overview keeps them (ADR-013). The first open uses them like any later open.

## Evidence

Release, 2880x1800 at 120 Hz (the 240 Hz monitor was not connected), Radeon 780M, build 26200. Previous build and this one
alternating, three runs each of 10 cycles with 5, 20 and 30 windows. Raw data: `benchmarks/results/frame-grid/`.

| | Before | After |
|---|---|---|
| Pace error p50 / p99 | 0.02 / 1.05 to 3.84 ms | 0.000 / 0.001 to 0.002 ms |
| Missed refreshes, open | 17 of 6539 | 17 of 6508 |
| Missed refreshes, close | 31 of 5080 | 29 of 5045 |
| Work per frame, mean | 0.199 ms | 0.196 ms |
| Command to first frame, later opens (5 / 20 / 30 windows) | 8.1 / 11.8 / 12.9 ms | 9.3 / 11.7 / 13.4 ms (noise: about ±1.5 ms between runs) |

First open after startup, `--bench-delay 5000`, 20 windows, four alternating runs each, with and without the warm-up
(UI thread + command to first frame): 61.2 ms → 51.7 ms. Later opens: 21.0 → 22.0 ms (noise). Cost at rest after startup:
working set +4.5 MB, private bytes +1.7 MB, dedicated GPU memory +1.5 MB.

## What failed on the way (measured, then replaced)

| Variant | Result |
|---|---|
| First refresh at or after now, grid asked once every 32 frames | 2.9x more missed refreshes |
| One refresh after the nearest | 2x more: a frame drawn between refreshes (a command) took the next refresh's time, and the frame at that refresh repeated it |
| Showing the overlay once, cloaked or off screen, before the first open | the first real show still cost 17 to 20 ms |

The frame loop wakes 0.002 to 0.016 refreshes after DWM's frame time; at times DWM reports the frame one refresh ahead.

## Not done

- The first time the overlay is shown still costs 15 to 20 ms on the UI thread (`SetWindowPos` with `SWP_SHOWWINDOW`). No
  cause found.
- Missed refreshes at 120 Hz are single refreshes, scattered in time, before and after: no systematic cause found to fix.
  The 240 Hz monitor, where ADR-013 measured 97.4 % at 30 windows, was not connected.
- Spring and stagger tuning: a matter of feel, left to the user (`entrance`, `exit` in `config.json`).
- Windows that open after startup still make their preview on the first open that shows them.
