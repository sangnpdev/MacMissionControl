# ADR-014: Closing a window from the overview

- Status: Accepted (`App::removeCard`, `App::sendCloses`, `App::settleCloses`, `SceneRenderer::setCardClose`)
- Date: 2026-12-16
- Extends: ADR-007 (traffic lights)

## Context

The close button of a card was hard to see: since the previews became composition visuals (ADR-011) it was drawn below them.

Closing a window looked like a flash, for two reasons:

- A destroyed window has no picture any more. The card was empty at once and was removed about 100 ms later, without an animation.
- Windows, and dock programs such as MyDockFinder, play their own closing effect at the real size and place of the window. A dock
  program does that in a topmost window, above the overview.

## Decision

1. The button is in its own layer above the cards: 28 px, light with a dark cross and a shadow, blue (`#0284C7`) under the mouse. It grows and fades in and out.
2. The card shrinks to 82 % and fades in 200 ms. `WM_CLOSE` is sent after 210 ms, so the window still has a picture until then. If the
   overview is closed earlier, it is sent at once. Minimizing plays the same animation but does not wait.
3. The card comes back if the window stays: as soon as a change is noticed while the window is disabled (it shows a question such as
   "Save changes?"), otherwise after 2 s.
4. `DWMWA_TRANSITIONS_FORCEDISABLED` is set on a window that we close, and cleared again if it stays.
5. For 1 s after a close or minimize, the overview moves back to the top when another program shows a topmost window.

The timers are one-shot and exist only after a click.

## Limits

- With plain DWM thumbnails (other Windows builds) the previews still cover most of the button.
- A question that the window asks is below the overview, as before. Click the card to get to it.
- A window that closes for another reason has no picture to fade; its card still disappears at once.
- An app that needs more than 2 s to close has its card back for that time.

## Tests

`closed_card_fades_and_its_button_is_above_it` (integration), `card_close_button_on_the_top_left_corner` (unit). `mc_testwin --ask` opens windows
that ask before closing; the card coming back was checked with it by hand, and so was the effect of MyDockFinder, with screenshots.
