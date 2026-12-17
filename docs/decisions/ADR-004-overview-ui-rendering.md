# ADR-004: Overview UI Rendering

- Status: Accepted (Phase 4)
- Date: 2026-11-23

## Context

The overview needs a backdrop, window titles and icons, hover/selection highlight with shadow, a
desktop strip and gesture-driven transitions. DWM draws every window thumbnail *above* all of the
overlay's own content (`windows-apis.md` §1.1), so nothing we draw can sit on top of a thumbnail.

## Decision

- **Direct2D into DirectComposition surfaces** (`SceneRenderer`): `DCompositionCreateDevice2` with a
  D2D device; `BeginDraw` returns an `ID2D1DeviceContext`. Static content is rasterized once when it
  changes; every frame only sets offsets, transforms and opacity.
- **Layer order** (bottom to top): backdrop, focus chrome, labels, strip; thumbnails on top (also as visuals, ADR-011).
  Everything we draw is placed *outside* the thumbnail rect (labels under the card, ring and shadow
  around it, strip in a band the layout reserves).
- **Backdrop = the monitor's wallpaper** from `IDesktopWallpaper` (public), drawn "Fill", dimmed by
  `dim.opacity`, optionally blurred (D2D Gaussian blur, `blur.intensity`). It hides the real windows
  behind the overview (Phase 1 known issue) and fades in/out with the transition. Rendered at half
  resolution (it is dimmed/blurred background) with mirrored overscan on both sides so the
  desktop-switch parallax never shows an edge. Built at startup (`prepare`) and on wallpaper
  change, so opening does not decode images.
- **Parallax**: during a desktop switch the backdrop crossfades between two visuals sharing one
  surface; the old one drifts by `-dir * width * parallax`, the new one comes from `+dir`. Cards move
  a full width, the backdrop a fraction of it.
- **Labels**: one small surface per card (icon + ellipsized title, per-monitor DPI), drawn before an
  animation starts and kept for the next open, never while something moves (ADR-012).
- **Focus chrome**: only the focused card gets a ring + soft shadow (one surface, re-rasterized when
  the focused size changes); the card scales by `hover.scale` with `hover.spring`.
- **Desktop strip**: one surface (tiles with the primary wallpaper preview, names, "+" button) plus a
  separate ring visual that springs to the current tile. The tile preview is cached and the strip is built in
  `prepare`: decoding a 4K wallpaper on every desktop switch froze the animation for about 120 ms
  (`desktop_switch_does_not_stall_the_animation` in `tests/integration_tests.cpp`).
- **A scroll during the entrance or the exit** starts from where the cards are (`exitProgress`), not from the open overview. What
  is left between a card and the line from its slot to its window goes away over a quarter of the gesture. It only counts
  against the direction the cards are going. A closing overview can be pulled back only if a scroll closed it: after a
  click or Esc the next scroll is meant for the window.
- **Gestures**: vertical scroll scrubs the exit (progress = scroll distance / 600 units, with rubber
  band); 140 ms without input = release; `GestureTracker` velocity + projection decide close vs. stay;
  the spring continues with the finger velocity. Horizontal scroll switches one desktop per swipe.
- **Quick Look** (`Space`): the focused card springs to its real size, or the largest size that fits below the
  strip, and the other cards fade to 15 %. Its thumbnail is registered again, because DWM draws thumbnails in
  registration order. The focus ring is hidden meanwhile: it is rasterized for the slot size.
- **Reduced motion** (`SPI_GETCLIENTAREAANIMATION`, read on every open): cards fade in place of moving, with the
  `dim` durations. A desktop switch fades without slide or parallax. The scroll gesture still follows the fingers.
- **Desktop tiles**: a click switches and then leaves the overview; Alt+click stays. The exit waits for
  `desktopTransition.duration`, because the new desktop's windows uncloak only after the switch.

## Rejected

| Option | Why |
|---|---|
| Shadows under every card | One surface per card (or a stretched shared one with distorted blur); hover shadow only is enough and cheap. |
| Full-resolution backdrop | 4x the GPU memory for a dimmed background. |
| Drawing labels on top of the thumbnail (macOS puts the icon over the window) | Impossible: DWM thumbnails are above our content. |
| `Windows.UI.Composition` backdrop brush | Needs the WinRT compositor next to DComp; the wallpaper backdrop gives the same look. |

## Consequences

- GPU memory now includes the backdrop surfaces even when idle (measured in `phase-4.md`).
- `IDesktopWallpaper` gives the wallpaper file; slideshows, Spotlight and positions other than
  "Fill" are approximated (solid background color if the file cannot be decoded).
- The strip shows the same wallpaper preview on every tile: per-desktop wallpapers and live previews
  of other desktops' windows are not shown.
