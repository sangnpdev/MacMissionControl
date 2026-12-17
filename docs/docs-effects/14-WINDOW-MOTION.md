# Window Motion

**Status:** planned effects unless explicitly marked POC. Priority governs delivery; all released effects are subject to M-01–M-20, rendering/physics contracts, resource caps, accessibility and acceptance gates. Numeric defaults remain proposed until measured. Assets must be original or appropriately licensed; maintain a manifest with creator, license, source and attribution. No effect is currently verified as implemented.

## E33 — Window Trail

**Priority:** P2  
**Visual target:** Fading translucent outlines behind fast-moving windows, suggesting momentum.

**Implementation behavior:** Record a short bounded geometry-only ring buffer during motion; render historical outlines clipped to allowed regions, then expire. This is not a captured window replica.

**User controls:** Trail length, opacity, speed threshold, color.

**Acceptance evidence (E33-AC):** Trail responds only to moves, expires promptly, no capture, no ghosts or overdraw on foreground windows.

**Common lifecycle:** Respect master off, exclusions, session state, monitor/DPI changes, overview suspension, bounded simulation/rendering and Reduce Motion. Release owned runtime resources on disable; preserve validated settings only.

## E34 — Focus Glow

**Priority:** P1  
**Visual target:** Subtle outline on the currently focused eligible window, optionally following accent color.

**Implementation behavior:** Observe verified foreground event; geometry-only border with rounded approximation and clipping; hide unknown/excluded window, no activation/real Z-order change.

**User controls:** Color, width, opacity, fade, per-app exclusion.

**Acceptance evidence (E34-AC):** Exactly eligible foreground glows, quick switch updates, no focus stealing, native controls readable.

**Common lifecycle:** Respect master off, exclusions, session state, monitor/DPI changes, overview suspension, bounded simulation/rendering and Reduce Motion. Release owned runtime resources on disable; preserve validated settings only.

## E35 — Window Ripple

**Priority:** P2  
**Visual target:** Short soft ripple from eligible focus, click or snap event.

**Implementation behavior:** Shared transient event signal and bounded ring animation; no click recording, event interception or capture; rate limit repeated events.

**User controls:** Triggers, duration, radius, opacity, color.

**Acceptance evidence (E35-AC):** Only configured events cause finite ripple, underlying action unaffected, reduce motion suppresses.

**Common lifecycle:** Respect master off, exclusions, session state, monitor/DPI changes, overview suspension, bounded simulation/rendering and Reduce Motion. Release owned runtime resources on disable; preserve validated settings only.

## E36 — Particle Dissolve

**Priority:** P2  
**Visual target:** Abstract particle burst within last known outline on close/minimize; not actual UI pixels dissolving.

**Implementation behavior:** Capture geometry metadata only, use generic synthetic particles at last valid bounds, clip and expire; close removes deposits immediately independently of burst.

**User controls:** Trigger, duration, particle count, color.

**Acceptance evidence (E36-AC):** No screenshot/OCR/texture of other app, real close/minimize unaffected, capped burst and cleanup.

**Common lifecycle:** Respect master off, exclusions, session state, monitor/DPI changes, overview suspension, bounded simulation/rendering and Reduce Motion. Release owned runtime resources on disable; preserve validated settings only.

## E37 — Magnetic Snap

**Priority:** P2  
**Visual target:** Subtle seam highlight or energy glint at successful snap.

**Implementation behavior:** Use verified existing snap event or confirmed geometry transition; render brief highlight only; do not implement/change real snap behavior as part of effect.

**User controls:** Color, duration, intensity, trigger.

**Acceptance evidence (E37-AC):** No false highlight from ordinary overlap; existing snap unchanged; unsupported detection safely disabled.

**Common lifecycle:** Respect master off, exclusions, session state, monitor/DPI changes, overview suspension, bounded simulation/rendering and Reduce Motion. Release owned runtime resources on disable; preserve validated settings only.

## E38 — Elastic Window

**Priority:** P3 / POC  
**Visual target:** Explore visual elasticity during window drag; do not promise actual foreign window deformation.

**Implementation behavior:** Only abstract outline/overlay approximation without capturing or manipulating target content; compare with existing supported animation APIs. Stop if no safe path.

**User controls:** Research only, no shipped control until approved.

**Acceptance evidence (E38-AC):** POC records feasibility, unsupported cases, input/focus and latency evidence; negative result acceptable.

**Common lifecycle:** Respect master off, exclusions, session state, monitor/DPI changes, overview suspension, bounded simulation/rendering and Reduce Motion. Release owned runtime resources on disable; preserve validated settings only.

## E39 — Spring Animation

**Priority:** P3 / POC  
**Visual target:** Explore spring easing for Velora-owned transitions or geometry proxy.

**Implementation behavior:** Use spring formula on owned visuals only; no foreign window animation patching; assess existing overview timings before any changes.

**User controls:** Research damping/stiffness ranges.

**Acceptance evidence (E39-AC):** POC shows bounded stable animation, no regression, separate maintainer approval for actual integration.

**Common lifecycle:** Respect master off, exclusions, session state, monitor/DPI changes, overview suspension, bounded simulation/rendering and Reduce Motion. Release owned runtime resources on disable; preserve validated settings only.

## E40 — Smooth Resize

**Priority:** P3 / POC  
**Visual target:** Explore smoothing geometry-only decoration during resize or Velora-owned windows.

**Implementation behavior:** Interpolate decoration only while remaining aligned to actual bounds; avoid lagging overlay and never take control of external resize.

**User controls:** Research visual smoothing limits.

**Acceptance evidence (E40-AC):** POC measures alignment/latency and native resize preservation; defer if stale geometry causes artifacts.

**Common lifecycle:** Respect master off, exclusions, session state, monitor/DPI changes, overview suspension, bounded simulation/rendering and Reduce Motion. Release owned runtime resources on disable; preserve validated settings only.

## E41 — Workspace Transition

**Priority:** P3 / POC  
**Visual target:** Explore subtle transitions during verified virtual desktop switch or Velora-owned workspace UI.

**Implementation behavior:** Use supported desktop membership/event data and owned visuals; no capture, undocumented shell manipulations or exposing other-desktop windows.

**User controls:** Research transition style and duration.

**Acceptance evidence (E41-AC):** POC proves desktop isolation, no ghosts, no foreign window changes, fallback hide if unsupported.

**Common lifecycle:** Respect master off, exclusions, session state, monitor/DPI changes, overview suspension, bounded simulation/rendering and Reduce Motion. Release owned runtime resources on disable; preserve validated settings only.

## Feasibility boundary

E38–E41 are research-only. A POC may demonstrate an approximation or conclude unsupported; neither result authorizes a production feature. No screenshot-based trail or dissolve, no patching third-party animation, no unsupported virtual desktop workaround. Record exact API references and test evidence per 02/04. E33–E37 are planned geometry-only effects, also subject to supported event detection.

