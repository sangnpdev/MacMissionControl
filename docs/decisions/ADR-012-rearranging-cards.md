# ADR-012: Rearranging cards by hand, and animations without late frames

- Status: Accepted (`slotPlaces` and `moveCard` in `src/ui/layout.cpp`, `App::dragTo`, `CompositorThread::placeDragged`)
- Date: 2026-12-16
- Extends: ADR-006 (layout), ADR-010 (drag to a desktop), ADR-011 (composition visuals)

## Context

A card could only be dragged onto a desktop tile. The user wants to move cards around inside the overview, with the other
cards sliding to their new positions, and no visible hitch. macOS has no such feature, so there is nothing to copy; the
behaviour follows reordering on iOS.

## Decision

### What moves

- Each card has a *place*: its slot grown halfway into the free space around it. Places never overlap and stay as they were
  when the drag began, so cards that make room do not change what is under the mouse.
- Over a place in the **same row**, the cards in between move up by one. Over a place in **another row**, the two cards
  trade places. Shifting through all rows would send most cards across the screen for one move.
- A card gets as large in its new place as it was or as the card that was there, if it fits. The rest of the cards do not move.
- The cards make room after the mouse has been over a place for 70 ms, so a quick pass does not stir up every card on the
  way. This is a one-shot timer that exists only during a drag.
- `Esc` restores the old arrangement. Over the desktop strip the old arrangement also comes back, because the window is about to leave.
- The arrangement is kept in memory for later opens, until the app exits. A resized window is fitted into its slot and new windows go into
  free space. It is given up only if that does not fit, or if a fresh layout would make the cards more than twice as large.
- Only cards on the same monitor take part. Dragging a window to another monitor is not supported.

### How it moves

- The position of the dragged card is locked to the mouse. Its size, its opacity and the small offset at the start are
  springs, so nothing jumps when it is picked up or when its new place has another size.
- On release the spring starts with the speed of the card, averaged over about 30 ms.
- With reduced motion the cards fade in place, as everywhere else.

### Late frames

Measured with the windows that were open on the development machine, then fixed:

| Cause | Change |
|---|---|
| Labels were drawn during the animation. The draw and the following commit took up to 28 ms | Labels are drawn before the clock starts, kept for the next open, and redrawn only when everything rests |
| Windows interrupted our thread for up to 52 ms | The compositor thread runs under MMCSS (`DisplayPostProcessing`) |
| Every mouse message woke the frame loop between two refreshes | While animating it waits for the compositor clock only |
| Labels moved in whole pixels under cards that move in fractions | Labels move in fractions and land on whole pixels |

MMCSS was compared in four alternating runs of about 8700 frames each. Without it, 19 and 15 frames were late (over 6.2 ms), the
worst by 43 and 52 ms. With it, none were.

A lost GPU device also took the backdrop and the desktop strip with it until the next open. Both are now rebuilt with the cards.

## Evidence

`benchmarks/run-phase1.ps1 -RealWindows -McArgs '--bench-rearrange'`, Release, 10 cycles; same machine as ADR-011. Every cycle
opens the overview, drags one card over five others, drops it and closes. "Real" is 17 ordinary application windows. Raw data:
`benchmarks/results/rearrange/`.

| Windows | Shown, open and close | Shown, rearranging | Longest gap, rearranging | Longest loop interval after the first open |
|---|---|---|---|---|
| 5 | 98.9 % | 99.9 % | 8.3 ms | 5.2 ms |
| 10 | 98.4 % | 99.9 % | 12.5 ms | 5.3 ms |
| 20 | 91.8 % | 99.8 % | 12.5 ms | 5.2 ms |
| 17, real | 94.8 % | 99.9 % | 8.3 ms | 5.2 ms |

- With 20 windows ADR-011 measured 99.2 % for opening and closing. The difference comes with the load on the machine: our own loop was on time.
- In one of ten opens over real windows DWM showed nothing for 46 ms, while our loop kept running. We cannot fix that from here.
- From the command to the first frame: 22.5 ms on average with 20 windows and 28.9 ms with the real ones (worst 58.6 ms), first cycle excluded. Most of
  it is waiting for DWM to take in the thumbnails (ADR-011).

Tests: `move_card_*` (unit), `scene_and_cards_come_back_after_a_lost_gpu_device` (simulated loss) and
`card_of_a_window_scaled_by_windows_is_complete` (integration), and the drag in `scripts/ui-smoke.ps1`.

## Not tested

- A real device loss. Resetting the GPU would disturb every running program, so the test only simulates it.
- Dragging by hand with a physical mouse or touchpad; all tests post messages.
- Rearranging on the second monitor.
