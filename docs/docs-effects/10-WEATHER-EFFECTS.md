# Weather effects

**Status:** planned effects unless explicitly marked POC. Priority governs delivery; all released effects are subject to M-01–M-20, rendering/physics contracts, resource caps, accessibility and acceptance gates. Numeric defaults remain proposed until measured. Assets must be original or appropriately licensed; maintain a manifest with creator, license, source and attribution. No effect is currently verified as implemented.

## E07 — Rain

**Priority:** P1  
**Visual target:** Fine slanted streaks, edge splashes and stylized translucent droplets; no real background refraction.

**Implementation behavior:** Wind-driven streaks collide with visible ledges, capped splash bursts, droplets adhere, merge and slide down permitted surface paths under gravity, fade/expire; no desktop capture.

**User controls:** Intensity, direction, drop size, streak length, splash toggle, droplet opacity, merge and run speed.

**Acceptance evidence (E07-AC):** Demonstrate merge and gravity flow, bounded droplet growth, clipping, no obscuring dense text, no black alpha artifacts.

**Common lifecycle:** Respect master off, exclusions, session state, monitor/DPI changes, overview suspension, bounded simulation/rendering and Reduce Motion. Release owned runtime resources on disable; preserve validated settings only.

## E08 — Frost

**Priority:** P1  
**Visual target:** Branching ice crystals gradually form from window corners/edges; fine detail with transparent interior.

**Implementation behavior:** Use bounded growth masks or branches, progress rate and melt, local anchors and clipping; no fullscreen texture fill or sampling actual pixels.

**User controls:** Growth/melt speed, depth, crystal scale, opacity, edge scope.

**Acceptance evidence (E08-AC):** Growth starts at corners, depth capped, melts on request, tracks moving window, no covering foreground or text.

**Common lifecycle:** Respect master off, exclusions, session state, monitor/DPI changes, overview suspension, bounded simulation/rendering and Reduce Motion. Release owned runtime resources on disable; preserve validated settings only.

## E09 — Fog

**Priority:** P2  
**Visual target:** Soft low-lying mist near bottom of display/Taskbar, slowly drifting.

**Implementation behavior:** Layered bounded translucent sprites or gradient noise; no window-data capture; exclude overlays, apps or protected regions via policy. Cheap quality mode.

**User controls:** Density, opacity, height, drift, taskbar scope.

**Acceptance evidence (E09-AC):** Fog stays in configured region, low contrast, seamless transitions, respects exclusions and low-power mode.

**Common lifecycle:** Respect master off, exclusions, session state, monitor/DPI changes, overview suspension, bounded simulation/rendering and Reduce Motion. Release owned runtime resources on disable; preserve validated settings only.

## E10 — Thunderstorm

**Priority:** P2  
**Visual target:** Rain and gusts with optional muted single lightning glows. Flashing OFF by default; reduce motion disables flashes unconditionally.

**Implementation behavior:** Compose E07 and bounded wind modulation; use gradual low-intensity light transition instead of rapid flashes. No strobe or repeated rapid pulses, no sound assumption.

**User controls:** Rain intensity, gusts, flash opt-in, flash intensity within safe bound.

**Acceptance evidence (E10-AC):** Default has no flashes; accessibility and quiet policy override opt-in; verify safe stable behavior and no burst backlog.

**Common lifecycle:** Respect master off, exclusions, session state, monitor/DPI changes, overview suspension, bounded simulation/rendering and Reduce Motion. Release owned runtime resources on disable; preserve validated settings only.

## E11 — Hail

**Priority:** P2  
**Visual target:** Small pale pellets, heavier fall and small rebounds.

**Implementation behavior:** Swept contact with restitution/friction; cap bounce count/lifetime, no default deposition; optional side collisions.

**User controls:** Density, pellet size, restitution, wind, bounce cap.

**Acceptance evidence (E11-AC):** Pellets rebound without tunneling/jitter/energy growth; expire and respect scene visibility.

**Common lifecycle:** Respect master off, exclusions, session state, monitor/DPI changes, overview suspension, bounded simulation/rendering and Reduce Motion. Release owned runtime resources on disable; preserve validated settings only.

## E12 — Rainbow

**Priority:** P2  
**Visual target:** Subtle translucent spectral arc or light band; gradual appearance/disappearance.

**Implementation behavior:** Analytic gradient or original sprite, stylized color dispersion without sampling application pixels; may follow E07 fade-out.

**User controls:** Intensity, position, arc scale, fade time.

**Acceptance evidence (E12-AC):** Smooth fade, legibility, clipped exclusions, no capture or expensive mandatory fullscreen effect.

**Common lifecycle:** Respect master off, exclusions, session state, monitor/DPI changes, overview suspension, bounded simulation/rendering and Reduce Motion. Release owned runtime resources on disable; preserve validated settings only.


