# Living Desktop

**Status:** planned effects unless explicitly marked POC. Priority governs delivery; all released effects are subject to M-01–M-20, rendering/physics contracts, resource caps, accessibility and acceptance gates. Numeric defaults remain proposed until measured. Assets must be original or appropriately licensed; maintain a manifest with creator, license, source and attribution. No effect is currently verified as implemented.

## E21 — Desktop Pets

**Priority:** P3  
**Visual target:** Original small cats, dogs or other characters walking, sleeping, resting and hopping between exposed ledges.

**Implementation behavior:** Bounded finite state machine (idle/walk/rest/jump/fall/hidden), surface-local anchors and reachable geometry graph, cursor proximity as nonblocking stimulus; no click capture needed.

**User controls:** Species, count, scale, speed, idle duration, proximity reaction.

**Acceptance evidence (E21-AC):** Pet stays on valid visible ledges, finds safe path or hides, handles disappearing windows, no arbitrary interaction with underlying apps.

**Common lifecycle:** Respect master off, exclusions, session state, monitor/DPI changes, overview suspension, bounded simulation/rendering and Reduce Motion. Release owned runtime resources on disable; preserve validated settings only.

## E22 — Living Nature

**Priority:** P3  
**Visual target:** Fine vines, leaves and flowers growing around edges, gentle wind.

**Implementation behavior:** Bounded branching graph, staged growth/decay, anchor and clip per window, cap branches and leaves; no full content obstruction.

**User controls:** Growth speed, species, maximum extent, wind, opacity.

**Acceptance evidence (E22-AC):** Growth visible and stops at cap; no ghost when close, safe overlap clipping; pause and reset.

**Common lifecycle:** Respect master off, exclusions, session state, monitor/DPI changes, overview suspension, bounded simulation/rendering and Reduce Motion. Release owned runtime resources on disable; preserve validated settings only.

## E23 — Blooming Mai

**Priority:** P2  
**Visual target:** Vietnamese mai branch at a window corner; buds open gradually into golden five-petal flowers. Distinct from falling Golden Mai E02.

**Implementation behavior:** Anchor branch animation to visible corner; bounded bud/flower states, subtle wind bend, release E02 petal particles, fade or hide on lifecycle events.

**User controls:** Branch count, scale, corner, bloom speed, petal release, wind.

**Acceptance evidence (E23-AC):** Bud-to-bloom progression, independent branch vs falling preset, follows corner, no geometry ghost, cap verified.

**Common lifecycle:** Respect master off, exclusions, session state, monitor/DPI changes, overview suspension, bounded simulation/rendering and Reduce Motion. Release owned runtime resources on disable; preserve validated settings only.

## E24 — Butterflies

**Priority:** P3  
**Visual target:** Small original butterflies with wing flap, gentle movement and occasional perching.

**Implementation behavior:** Bounded path steering and perch state on eligible surface, avoid cursor via capped force, replan on movement/destroy; no precise arbitrary window contour required.

**User controls:** Count, species, speed, perch rate, proximity reaction.

**Acceptance evidence (E24-AC):** Flap and perch visible, departs near cursor, no hidden-surface perch or stale anchors.

**Common lifecycle:** Respect master off, exclusions, session state, monitor/DPI changes, overview suspension, bounded simulation/rendering and Reduce Motion. Release owned runtime resources on disable; preserve validated settings only.

## E25 — Miniature World

**Priority:** P3  
**Visual target:** Small penguins, snowmen or other original miniature characters inhabiting desktop edges.

**Implementation behavior:** Reuse entity anchors, E01 snow optional, bounded idle/walk interactions, no separate engine.

**User controls:** Characters, count, size, speed, snow composition.

**Acceptance evidence (E25-AC):** Characters remain on eligible ledges and follow slow motion, hide/recover on lifecycle, no interference or excessive entity count.

**Common lifecycle:** Respect master off, exclusions, session state, monitor/DPI changes, overview suspension, bounded simulation/rendering and Reduce Motion. Release owned runtime resources on disable; preserve validated settings only.


