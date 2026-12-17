# Cursor effects

**Status:** planned effects unless explicitly marked POC. Priority governs delivery; all released effects are subject to M-01–M-20, rendering/physics contracts, resource caps, accessibility and acceptance gates. Numeric defaults remain proposed until measured. Assets must be original or appropriately licensed; maintain a manifest with creator, license, source and attribution. No effect is currently verified as implemented.

## E42 — Cursor Trail

**Priority:** P1  
**Visual target:** Short ephemeral line or particles following pointer motion.

**Implementation behavior:** Transient positions in bounded short-lived ring solely for drawing trail, coalesce/sample at frame cadence, clear on off/lock, never persist or log.

**User controls:** Length, fade, color, density, opacity.

**Acceptance evidence (E42-AC):** Trail decays, no input interception, no persisted history, idle has no trail work.

**Common lifecycle:** Respect master off, exclusions, session state, monitor/DPI changes, overview suspension, bounded simulation/rendering and Reduce Motion. Release owned runtime resources on disable; preserve validated settings only.

## E43 — Click Ripple

**Priority:** P1  
**Visual target:** Small ring expanding at click location.

**Implementation behavior:** Only approved minimal click signal while enabled (no keys, target contents or history), nonblocking observer; cap repeated ripples and discard event after animation.

**User controls:** Button scope if supported, radius, duration, color, opacity.

**Acceptance evidence (E43-AC):** Underlying click/drag unchanged; no logging; observer removed on disable; no excessive flashing.

**Common lifecycle:** Respect master off, exclusions, session state, monitor/DPI changes, overview suspension, bounded simulation/rendering and Reduce Motion. Release owned runtime resources on disable; preserve validated settings only.

## E44 — Particle Attraction

**Priority:** P1  
**Visual target:** Environmental particles softly attracted or repelled near cursor.

**Implementation behavior:** Reuse ephemeral cursor position and bounded radial force (06); no dedicated hook if existing source valid.

**User controls:** Attract/repel, radius, strength, compatible effects.

**Acceptance evidence (E44-AC):** Force finite at center, stops outside radius or on lock, no separate unbounded emitter.

**Common lifecycle:** Respect master off, exclusions, session state, monitor/DPI changes, overview suspension, bounded simulation/rendering and Reduce Motion. Release owned runtime resources on disable; preserve validated settings only.

## E45 — Cursor Spotlight

**Priority:** P1  
**Visual target:** Presentation aid: soft focus region surrounding cursor while surrounding area optionally dims modestly.

**Implementation behavior:** Click-through overlay mask with low contrast, bounds and explicit opt-in; foreground exclusion and accessibility; no desktop content capture.

**User controls:** Radius, softness, dim amount, activation shortcut if compatible.

**Acceptance evidence (E45-AC):** Cursor remains usable at mixed DPI; no covered secure/fullscreen surface, instant off, no new shortcut conflict.

**Common lifecycle:** Respect master off, exclusions, session state, monitor/DPI changes, overview suspension, bounded simulation/rendering and Reduce Motion. Release owned runtime resources on disable; preserve validated settings only.

## Input privacy

Never intercept/suppress input. Prefer existing verified transient input source; use documented nonblocking observation only after audit, and stop subscriptions on disable. No keyboard event capture for effects, no raw click/pointer logs, no metadata associating input with app identity. Short-lived positions needed solely for visual trail are bounded and cleared; this is not behavioral tracking. See 20.

