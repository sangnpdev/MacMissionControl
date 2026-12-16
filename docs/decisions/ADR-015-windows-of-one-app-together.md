# ADR-015: Windows of One App Together

- Status: Accepted
- Date: 2026-12-16
- Extends: ADR-006 (layout), ADR-012 (rearranging by hand)

## Context

The overview placed windows only by where they are on the desktop, so two windows of the same app could end up at opposite
ends of the screen. macOS has the option "Group windows by application" for this.

## Decision

`layoutOverview` takes an optional group id per window. `App::plan` gives every window of the same program, on the same
monitor, the same id.

- **Exactly two windows** are laid out as one wide window and split afterwards. They are always side by side, one gap apart
  unless the size cap makes them smaller, in their left-to-right order on the desktop.
- **Three or more** share one region. The partition does not cut through a group while a region holds more than one group, so
  no window of another app can get in between. Inside the region the normal layout applies.
- Groups are ordered by the common center of their windows. An app with one window is placed as before.

Cells are still disjoint, so cards cannot overlap.

A new window that opens while the overview is shown normally takes free space (ADR-006). If its app already has a window
there, everything is laid out again, so the new one lands next to it. A layout the user arranged by hand (ADR-012) is kept.

The program is the path of the executable. A UWP window belongs to `ApplicationFrameHost.exe`, so the process of its
`CoreWindow` is used. App Exposé uses the same function and now shows one UWP app instead of all of them. If that process is not there
(a suspended app) or the path cannot be read, the window stays on its own.

## Alternatives

| Option | Why not |
|---|---|
| Prefer a vertical cut when a region holds the two windows of an app | Tried first. The size estimate did not know about the pair and could give it a tall region, so they were stacked. |
| Cards of one app stacked with an offset, as macOS does | The user asked for no overlap. |
| A setting to turn it off | Nobody has asked for it yet. |

## Limits

- Web apps installed from a browser run in the browser's program, so they are grouped with its windows.
- Two wide windows side by side need a wide region, so they can be smaller than two stacked ones, most of all on a portrait monitor.

## Evidence

Unit tests `layout_keeps_windows_of_one_app_together`, `layout_puts_two_windows_of_one_app_side_by_side`,
`layout_without_shared_apps_is_unchanged` and `layout_new_window_goes_next_to_its_app`. Also checked on screen with 16 real
windows plus two test programs with two and three windows. Not checked on screen: UWP apps with several windows.
