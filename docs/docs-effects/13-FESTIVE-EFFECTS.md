# Festive effects

**Status:** planned effects unless explicitly marked POC. Priority governs delivery; all released effects are subject to M-01–M-20, rendering/physics contracts, resource caps, accessibility and acceptance gates. Numeric defaults remain proposed until measured. Assets must be original or appropriately licensed; maintain a manifest with creator, license, source and attribution. No effect is currently verified as implemented.

## E26 — Vietnamese Tet

**Priority:** P1  
**Visual target:** Warm Vietnamese Lunar New Year: Golden Mai and Peach Blossom, original red lantern decorations, warm golden glow; region/style choice can prefer mai or đào.

**Implementation behavior:** Compose E02/E03 and bounded lantern sprites/anchors plus gentle lighting. No mandatory sound or network. Calendar rule is optional; local dates configurable.

**User controls:** Mai/đào mix, lantern count, glow, density, season schedule.

**Acceptance evidence (E26-AC):** Both botanical identities retained, combined budget honored, lanterns clip, correct manually specified dates, one-click disable.

**Common lifecycle:** Respect master off, exclusions, session state, monitor/DPI changes, overview suspension, bounded simulation/rendering and Reduce Motion. Release owned runtime resources on disable; preserve validated settings only.

## E27 — Mid-Autumn

**Priority:** P2  
**Visual target:** Vietnamese Mid-Autumn star lanterns (đèn ông sao), soft moonlight and motes.

**Implementation behavior:** Original lantern sprites with gentle sway, bounded moonlight gradient and E14-like particles. Optional local calendar schedule.

**User controls:** Lantern style, count, moon glow, drift.

**Acceptance evidence (E27-AC):** Recognizable star lantern, no excessive opacity, schedule and exclusions work.

**Common lifecycle:** Respect master off, exclusions, session state, monitor/DPI changes, overview suspension, bounded simulation/rendering and Reduce Motion. Release owned runtime resources on disable; preserve validated settings only.

## E28 — Christmas

**Priority:** P2  
**Visual target:** Winter snow banks, frost and tasteful festive lights/decorations.

**Implementation behavior:** Compose E01/E08 bounded edge decorations; steady/dim light by default, no rapid flashing. Avoid covering window controls.

**User controls:** Snow/frost, lights, decor density, color.

**Acceptance evidence (E28-AC):** Snow and frost behave as base effects, lights static or smooth, accessibility honored, combined budgets.

**Common lifecycle:** Respect master off, exclusions, session state, monitor/DPI changes, overview suspension, bounded simulation/rendering and Reduce Motion. Release owned runtime resources on disable; preserve validated settings only.

## E29 — New Year

**Priority:** P2  
**Visual target:** Brief confetti shower, small golden light particles, celebratory tone.

**Implementation behavior:** Time-limited capped burst, gravity/tumble and fade; no repeated automatic bursts after resume.

**User controls:** Burst count, palette, duration, manual/schedule trigger.

**Acceptance evidence (E29-AC):** Finite burst ends, no backlog, rate limit repeated triggers, no full-screen flashing.

**Common lifecycle:** Respect master off, exclusions, session state, monitor/DPI changes, overview suspension, bounded simulation/rendering and Reduce Motion. Release owned runtime resources on disable; preserve validated settings only.

## E30 — Halloween

**Priority:** P2  
**Visual target:** Tiny original pumpkins, autumn leaves and soft spooky mist.

**Implementation behavior:** Compose E06/E09 and bounded decorative sprites on exposed ledges. No jump scare or sudden audio.

**User controls:** Pumpkin count, fog level, leaves, opacity.

**Acceptance evidence (E30-AC):** Decor follows eligible surfaces, respects readability and quiet mode, shared caps.

**Common lifecycle:** Respect master off, exclusions, session state, monitor/DPI changes, overview suspension, bounded simulation/rendering and Reduce Motion. Release owned runtime resources on disable; preserve validated settings only.

## E31 — Valentine's Day

**Priority:** P2  
**Visual target:** Soft rose petals, tiny hearts and gentle light.

**Implementation behavior:** Distinct petal sprite variants and slow falling/floating hearts, optional sparse deposits, no unrelated branded artwork.

**User controls:** Petal/heart ratio, palette, density, glow.

**Acceptance evidence (E31-AC):** Natural fade, bounded deposits, no excessive occlusion.

**Common lifecycle:** Respect master off, exclusions, session state, monitor/DPI changes, overview suspension, bounded simulation/rendering and Reduce Motion. Release owned runtime resources on disable; preserve validated settings only.

## E32 — Birthday

**Priority:** P2  
**Visual target:** Original balloons and finite confetti burst.

**Implementation behavior:** Balloons rise with bounded paths, confetti falls and expires, optional manual or user-defined date. No storing recipient personal details beyond optional local schedule.

**User controls:** Balloon count, palette, burst, duration, schedule.

**Acceptance evidence (E32-AC):** Temporary effect expires and returns to prior intent, rate limits, no personal-data transmission.

**Common lifecycle:** Respect master off, exclusions, session state, monitor/DPI changes, overview suspension, bounded simulation/rendering and Reduce Motion. Release owned runtime resources on disable; preserve validated settings only.

## Composition contract

Preset layers must reference versioned effect descriptors, not duplicate engines. Allocate a shared global budget before activating layers; if unsupported or disabled, skip that layer and show degraded status. Manual activation always available irrespective of schedule; a festive preset cannot override master off, exclusions, security or accessibility. Dates of lunar festivals must be validated for intended year and locale; do not assume Gregorian recurrence. See 16.

