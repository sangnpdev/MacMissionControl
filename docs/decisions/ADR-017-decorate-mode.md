# ADR-017: Decorate Mode

- Status: Accepted
- Date: 2026-12-19
- Extends: ADR-016

## Context

Users want to decorate their screen for a theme with things they choose: a snowman, gift boxes or Santa at Christmas, and the same idea for other themes, including pictures of their own. Each item must be movable anywhere on the screen and turnable through 360°. Everything must be saved on the user's disk as files, with no database.

## Decision

- **Model** (`src/effects/decor_model.cpp`, pure, unit-tested):
  - `decor.json` holds one scene per theme, with at most 64 items per scene and 128 scenes.
  - An item records a sprite kind and variant, or a managed texture id.
  - It also records the monitor's device name, its centre as a fraction of that monitor, its size in DIP (16–480), its angle (−180…180°) and whether it is flipped.
  - The file is saved atomically and keeps a `.bak`.
- **Editor** (`src/app/decorate_window.cpp`): a full-screen window over one monitor, opened from *Themes → Decorate Screen…*.
  - It lives on the UI thread and uses its own small D3D11/D2D/DirectComposition device, so it can draw with per-pixel transparency.
  - The device, the window and the sprite atlas exist only while the editor is open.
  - It draws only when something changes. While springs run, frames come from `frame_pacer`.
  - It never touches Mission Control's compositor-thread device.
- **Interaction**, macOS-like:
  - A sticker lifts with a soft shadow while it is dragged.
  - The scroll wheel turns it with a spring: 15° per notch, 5° with Ctrl. A handle turns it freely; Shift snaps to 15°.
  - Shift+scroll or the corner handle changes its size.
  - Right-click or Delete shrinks it away. F flips it. Ctrl+D duplicates it. The arrow keys nudge it.
  - The dock at the bottom grows its icons toward the pointer, like the macOS Dock.
  - Esc, Enter or *Done* closes the editor, and so does losing focus, so the screen is never trapped.
  - Under Reduce Motion, every spring jumps to its end.
- **Display.**
  - The effects overlay draws a theme's stickers, click-through, while that theme is on screen. They pop in one after another on a spring.
  - While the editor is open, the overlay leaves them out, so they are not drawn twice.
  - When the user finishes with stickers placed, that theme becomes the hand-picked theme, so the stickers show right away.
- **Own pictures** go through the existing safe importer: 2 MiB and 512×512 at most, re-encoded to a managed PNG named by a content hash.

## Consequences

- Stickers show only while effects are on and their theme is on screen.
- A monitor that is gone falls back to the primary monitor.
- Hit testing and placement are pure functions with tests. The editor's own drawing was checked by building only. It has not been run on a desktop yet.
