# Seasonal effects

**Status:** planned effects unless explicitly marked POC. Priority governs delivery; all released effects are subject to M-01–M-20, rendering/physics contracts, resource caps, accessibility and acceptance gates. Numeric defaults remain proposed until measured. Assets must be original or appropriately licensed; maintain a manifest with creator, license, source and attribution. No effect is currently verified as implemented.

## E01 — Winter Snow

**Priority:** P0  
**Visual target:** Signature preset: soft white flakes in multiple sizes and velocities; slight wind sway and natural opacity. Snow must visibly accumulate as an irregular bank on exposed top ledges and taskbar, not a fixed decoration.

**Implementation behavior:** Use snow emitter, swept top collision, snow heightfield; slow movement anchors local bins, fast drag sheds into lower eligible ledges, gradual melt; cursor can perturb falling flakes. Respect visibility when maximized or offscreen.

**User controls:** Density, flake size, fall speed, wind, maximum depth, melt rate, shedding, taskbar, cursor interaction.

**Acceptance evidence (E01-AC):** Observe growth, cap, irregular crest, slow/fast drag, lower ledge catch, melt with spawning off, overlap clipping, minimize/restore and close. No floating bank after moving or closing.

**Common lifecycle:** Respect master off, exclusions, session state, monitor/DPI changes, overview suspension, bounded simulation/rendering and Reduce Motion. Release owned runtime resources on disable; preserve validated settings only.

## E02 — Golden Mai — Vietnamese yellow mai

**Priority:** P0  
**Visual target:** Signature Vietnamese Tet botanical effect, inspired by Ochna integerrima (hoa mai vàng). Author distinct five-petal default whole blossoms, separate petals, golden-orange stamens, natural yellow shades, multiple silhouettes, scale and rotation. Do not mistake it for European apricot or recolor Sakura. Suggested palette #FFF2A6, #FFE45C, #FFD329, #EAB308, #F59E0B; foliage #64854A optional.

**Implementation behavior:** Mix full-flower and petal emitters; flutter, lilt and spin; discrete scattered deposition on window and taskbar; wind/cursor perturbation; slow moves retain, fast moves scatter, detached particles may settle below. Optional subtle golden glow and gradual fading. Blooming branches are separate E23.

**User controls:** Whole blossom/petal ratio, density, scale, flutter, wind, accumulation capacity, adhesion, scattering, fade, subtle glow, taskbar, cursor.

**Acceptance evidence (E02-AC):** Inspect asset provenance and compare E02/E03/E04 silhouettes and motion side by side; five-petal whole flower and independent petals visible; verify scattered deposits and all E01 lifecycle/occlusion tests; no flat yellow snow bank.

**Common lifecycle:** Respect master off, exclusions, session state, monitor/DPI changes, overview suspension, bounded simulation/rendering and Reduce Motion. Release owned runtime resources on disable; preserve validated settings only.

## E03 — Peach Blossom

**Priority:** P0  
**Visual target:** Vietnamese Tet hoa đào pink blossoms and loose petals; distinct branch-independent blossom shape and color variations, not Sakura asset reuse or mai recolor.

**Implementation behavior:** Shared particle/material engine with its own drag, flutter and adhesion; sparse deposits on exposed edges; follow window on slow move and release with fast move/wind. Whole flowers and loose petals.

**User controls:** Density, blossom/petal mix, size, wind, accumulation, adhesion, fade.

**Acceptance evidence (E03-AC):** Compare distinct shapes/material behavior against E02/E04; exposed ledge deposition, drag, resize, occlusion and destruction; no duplicate deposits.

**Common lifecycle:** Respect master off, exclusions, session state, monitor/DPI changes, overview suspension, bounded simulation/rendering and Reduce Motion. Release owned runtime resources on disable; preserve validated settings only.

## E04 — Sakura — Cherry Blossom

**Priority:** P0  
**Visual target:** Distinct cherry blossom petal silhouette (e.g. notched petal), gentle pink tones, soft falling motion. Use original/licensed artwork.

**Implementation behavior:** Oscillatory flutter, spin and wind; individual petals settle discretely, slip or blow off edges, react to cursor. Maintain material profile independent of peach and mai.

**User controls:** Density, color variant, drift, rotation, cursor, accumulation, scattering.

**Acceptance evidence (E04-AC):** Petal shape and flutter identifiable in fixture; slow movement anchored, fast scattering, clipping and close release; visual comparison with E02/E03.

**Common lifecycle:** Respect master off, exclusions, session state, monitor/DPI changes, overview suspension, bounded simulation/rendering and Reduce Motion. Release owned runtime resources on disable; preserve validated settings only.

## E05 — Summer Breeze

**Priority:** P1  
**Visual target:** Warm soft light from screen corner, subtle floating dust motes and mild heat-like shimmer. Night composition may include E13.

**Implementation behavior:** Low-density dust in directional wind; bounded translucent gradients, stylized wavering air without sampling desktop pixels; exclude text-heavy regions if configured.

**User controls:** Light direction, warmth, intensity, mote density, breeze, shimmer toggle.

**Acceptance evidence (E05-AC):** Verify gentle gradient and motes without full-screen readability loss or refraction/capture; reduce motion removes shimmer; no mandatory extra render pass.

**Common lifecycle:** Respect master off, exclusions, session state, monitor/DPI changes, overview suspension, bounded simulation/rendering and Reduce Motion. Release owned runtime resources on disable; preserve validated settings only.

## E06 — Autumn Leaves

**Priority:** P0  
**Visual target:** Gold, orange and red leaves with distinct species-inspired original silhouettes and varied scale; natural tumble rather than identical sprites.

**Implementation behavior:** Discrete leaves settle, overlap within stack cap, slide off edges, follow slow moves and scatter with wind/fast moves/cursor; rotation responds to material.

**User controls:** Leaf variants, seasonal palette, density, tumble, wind, deposit capacity, cursor.

**Acceptance evidence (E06-AC):** Varied silhouettes, stable deposition and slide behavior; test E01 lifecycle, occlusion, taskbar and cap; no solid orange bank.

**Common lifecycle:** Respect master off, exclusions, session state, monitor/DPI changes, overview suspension, bounded simulation/rendering and Reduce Motion. Release owned runtime resources on disable; preserve validated settings only.


