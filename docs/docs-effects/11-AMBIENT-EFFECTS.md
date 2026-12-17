# Ambient effects

**Status:** planned effects unless explicitly marked POC. Priority governs delivery; all released effects are subject to M-01–M-20, rendering/physics contracts, resource caps, accessibility and acceptance gates. Numeric defaults remain proposed until measured. Assets must be original or appropriately licensed; maintain a manifest with creator, license, source and attribution. No effect is currently verified as implemented.

## E13 — Fireflies

**Priority:** P0  
**Visual target:** Small warm yellow-green lights, naturally asynchronous glow.

**Implementation behavior:** Slow seeded paths, phase-offset pulsing, optional cursor avoidance; no obligatory collision or deposits; low-rate emitter.

**User controls:** Count, hue, speed, glow, pulse strength.

**Acceptance evidence (E13-AC):** No synchronized blinking, stable count, visible but subtle motion; no unnecessary collision work.

**Common lifecycle:** Respect master off, exclusions, session state, monitor/DPI changes, overview suspension, bounded simulation/rendering and Reduce Motion. Release owned runtime resources on disable; preserve validated settings only.

## E14 — Stardust

**Priority:** P0  
**Visual target:** Tiny points and occasional smooth shooting stars.

**Implementation behavior:** Long-lived low-density points and capped short streak emitter, soft twinkle (not flash), age/fade.

**User controls:** Density, star size, streak frequency, speed, brightness.

**Acceptance evidence (E14-AC):** Rare streaks, independent twinkle, no sudden full-screen flash or spikes; deterministic cap.

**Common lifecycle:** Respect master off, exclusions, session state, monitor/DPI changes, overview suspension, bounded simulation/rendering and Reduce Motion. Release owned runtime resources on disable; preserve validated settings only.

## E15 — Aurora

**Priority:** P2  
**Visual target:** Flowing translucent ribbons around screen edges, green/purple palette.

**Implementation behavior:** Bounded procedural mesh/gradient or licensed texture; low-frequency motion; no desktop-pixel sampling.

**User controls:** Palette, ribbon count, placement, opacity, flow.

**Acceptance evidence (E15-AC):** Smooth edges, no seams or visual block, bounded GPU cost; static fallback.

**Common lifecycle:** Respect master off, exclusions, session state, monitor/DPI changes, overview suspension, bounded simulation/rendering and Reduce Motion. Release owned runtime resources on disable; preserve validated settings only.

## E16 — Embers

**Priority:** P1  
**Visual target:** Small amber sparks rising and gradually extinguishing.

**Implementation behavior:** Upward drift, drag, turbulence, soft glow; fade at end of lifetime; no flame covering content.

**User controls:** Count, rise speed, glow, color, lifetime.

**Acceptance evidence (E16-AC):** Particles rise, never grow into unbounded fire, fade naturally; cap enforced.

**Common lifecycle:** Respect master off, exclusions, session state, monitor/DPI changes, overview suspension, bounded simulation/rendering and Reduce Motion. Release owned runtime resources on disable; preserve validated settings only.

## E17 — Bubbles

**Priority:** P1  
**Visual target:** Translucent iridescent bubbles with subtle highlights.

**Implementation behavior:** Buoyant wobble, optional side/edge bounce, bounded pop on cursor proximity; no cursor interception or screen sampling.

**User controls:** Count, radius, ascent, bounce, pop, opacity.

**Acceptance evidence (E17-AC):** Bubbles bounce/pop only when configured; actual clicks and drag pass through; no lingering popped object.

**Common lifecycle:** Respect master off, exclusions, session state, monitor/DPI changes, overview suspension, bounded simulation/rendering and Reduce Motion. Release owned runtime resources on disable; preserve validated settings only.

## E18 — Underwater

**Priority:** P2  
**Visual target:** Blue ambience, rising bubbles and gently drifting luminous sea-life silhouettes.

**Implementation behavior:** Compose E17-like emitters, low-count spline entities and limited gradient, no capture or true caustics required.

**User controls:** Tint, density, entity count, speed, glow.

**Acceptance evidence (E18-AC):** Smooth paths and fade, readability preserved, caps independent for particles/entities.

**Common lifecycle:** Respect master off, exclusions, session state, monitor/DPI changes, overview suspension, bounded simulation/rendering and Reduce Motion. Release owned runtime resources on disable; preserve validated settings only.

## E19 — Magic Dust

**Priority:** P2  
**Visual target:** Soft luminous motes with optional attraction/repulsion around cursor.

**Implementation behavior:** Seeded drift and bounded radial field; decay glitter, shared cursor service without recording input.

**User controls:** Color, density, field strength/radius, glow.

**Acceptance evidence (E19-AC):** Smooth falloff, stable at zero distance, no cursor history; effect ceases on lock/off.

**Common lifecycle:** Respect master off, exclusions, session state, monitor/DPI changes, overview suspension, bounded simulation/rendering and Reduce Motion. Release owned runtime resources on disable; preserve validated settings only.

## E20 — Digital Rain

**Priority:** P2  
**Visual target:** Original digital glyph rain with soft trailing characters, not copied film artwork.

**Implementation behavior:** Bounded text/glyph atlas and independent columns; select original/licensed font and glyphs, generate synthetic characters unrelated to user input.

**User controls:** Glyph set, columns, speed, color, trail length.

**Acceptance evidence (E20-AC):** No actual keyboard/content-derived text, capped glyphs, safe font/licensing, no dense flashing.

**Common lifecycle:** Respect master off, exclusions, session state, monitor/DPI changes, overview suspension, bounded simulation/rendering and Reduce Motion. Release owned runtime resources on disable; preserve validated settings only.


