# 00 — Product vision

## Objective

Velora evolves an existing native Windows Mission Control-style overview into an independent desktop experience. The current overview remains a first-class feature. Atmosphere adds environmental effects that respond to desktop geometry, not just animated wallpaper. Motion, Cursor, Automation and Studio build on the same optional engine.

## Product principles

1. Performance: native, low-overhead rendering, bounded memory and no idle simulation when disabled.
2. Aesthetics: natural, refined, unobtrusive motion, original and legally usable assets.
3. Customization: granular preferences, presets, per-monitor and per-app scope, clear off switch.
4. Privacy and security: local-first, geometry-only tracking, least privilege, no system modification.
5. Reliability: effects failures cannot prevent existing overview usage.

## Scope and hierarchy

| Module | Ideas | Count |
|---|---|---:|
| Atmosphere / Seasonal | E01–E06: Winter Snow, Golden Mai, Peach Blossom, Sakura, Summer Breeze, Autumn Leaves | 6 |
| Atmosphere / Weather | E07–E12: Rain, Frost, Fog, Thunderstorm, Hail, Rainbow | 6 |
| Atmosphere / Ambient | E13–E20: Fireflies, Stardust, Aurora, Embers, Bubbles, Underwater, Magic Dust, Digital Rain | 8 |
| Atmosphere / Living Desktop | E21–E25: Desktop Pets, Living Nature, Blooming Mai, Butterflies, Miniature World | 5 |
| Atmosphere / Festive | E26–E32: Vietnamese Tet, Mid-Autumn, Christmas, New Year, Halloween, Valentine's Day, Birthday | 7 |
| Motion | E33–E41, including four POC-only ideas | 9 |
| Cursor | E42–E45 | 4 |
| Automation | Dynamic Effects | separate capability |
| Studio | Effect Studio | separate capability |

Total: 45 ideas, 41 planned and 4 research-only (E38–E41). Neither automation nor the editor is counted as an effect. Existing window management, gestures, spaces, focus and other future Velora features are not authorized for unrelated redevelopment by this spec.

## Signature experiences

- E01 MUST demonstrate visibly growing snow banks on exposed window edges and taskbar, following the surface as windows move, shedding under fast movement and melting over time.
- E02 Golden Mai is a P0 signature: Vietnamese yellow mai (Ochna integerrima), default five-petal blossoms, golden-orange stamens, separate petal and whole-flower variants. It is not a tinted Sakura.
- E03 Peach Blossom and E04 Sakura MUST have distinct authored silhouettes, texture sets and material parameters. Vietnamese Tet combines E02 and E03; Blooming Mai is a later animated plant system, not a P0 obligation.
- Effects are supplemental; legibility, input reliability and focus must remain intact.

## Boundaries

No replacement shell, desktop compositor modification, kernel driver, capture of arbitrary application content, or promise of drawing on protected screens. Effects on unrelated windows are visual approximations unless a supported API is explicitly verified. Secure desktop, exclusive fullscreen, unusual window shapes and inaccessible windows may be excluded. Thumbnail integration in overview is future scope. No online service required for base features. Real weather is optional and consent-based.

## Success

A user can enable a subtle preset and observe particles settle on visible surfaces, move windows without focus or input changes, open their existing overview with no visible overlay conflict, and disable effects with resource recovery. Benchmark against the original build under the same environment. Later effect families reuse bounded shared components rather than introducing competing renderers.

