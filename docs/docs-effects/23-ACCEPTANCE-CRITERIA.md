# 23 — Acceptance criteria and coverage

All items currently **NOT TESTED**; no source/runtime audit has occurred. This is the master gate, not a claim of readiness. A release only covers implemented and approved phases; deferred ideas remain in backlog. Evidence must name build/commit, Windows environment and raw test/benchmark locations.

## AC-G: Common release gates

| Gate | Acceptance criteria | Evidence |
|---|---|---|
| G01 Audit | actual architecture, supported APIs, existing component reuse and baseline documented | 02 A-01–06 |
| G02 Overlay | visible alpha, non-activating click-through, correct focus and no real Z-order change | T02–03, REN-05 |
| G03 Geometry | correct exposed ledges, occlusion, exclusions, moving window, monitor/DPI, unknown hides | T07–12, COL |
| G04 Lifecycle | off stops resources, lock/sleep/fullscreen safe, device recovery bounded | T01, T13, T15, T19 |
| G05 Overview | no existing behavior or visual regressions; transition suppression; fault isolation | T14, T22, T24, MC |
| G06 Physics | deterministic step, finite bounded state, material-specific responses and caps | PHY, PAR, SUR tests |
| G07 Botanical | separate Golden Mai E02, Peach E03, Sakura E04 assets/profiles; E02 P0 | T05–06 and per-effect AC |
| G08 Privacy/security | no injection/admin/content capture/history; validated import; no offline network | T03/T16/T20, SEC |
| G09 Accessibility | reduced motion, no rapid flashes, safe controls and visibility | T18, UX |
| G10 Performance | paired benchmark meets agreed budgets, no leaks or meaningful regression | 21/T19 |
| G11 Configuration | validated settings/preset, migration, reset, independent toggle, master priority | T01, T16–18/T21 |
| G12 Traceability | every released effect AC verified; POC ideas not claimed as delivered | T23, catalog |
| G13 Recovery | engine/device/worker fault hides safely while overview remains available | T15/T22 |

## Effect acceptance register

Each E-ID has detailed E-ID-AC in its owning document (09–15). Every planned effect requires its own test plus relevant G02–G13 gates. Status is initially NOT TESTED. Research ideas require a feasibility report, not a release implementation.

| ID | Effect | Priority | Owner doc | Status |
|---|---|---|---|---|
| E01 | Winter Snow | P0 | 09 | NOT TESTED |
| E02 | Golden Mai | P0 | 09 | NOT TESTED |
| E03 | Peach Blossom | P0 | 09 | NOT TESTED |
| E04 | Sakura | P0 | 09 | NOT TESTED |
| E05 | Summer Breeze | P1 | 09 | NOT TESTED |
| E06 | Autumn Leaves | P0 | 09 | NOT TESTED |
| E07 | Rain | P1 | 10 | NOT TESTED |
| E08 | Frost | P1 | 10 | NOT TESTED |
| E09 | Fog | P2 | 10 | NOT TESTED |
| E10 | Thunderstorm | P2 | 10 | NOT TESTED |
| E11 | Hail | P2 | 10 | NOT TESTED |
| E12 | Rainbow | P2 | 10 | NOT TESTED |
| E13 | Fireflies | P0 | 11 | NOT TESTED |
| E14 | Stardust | P0 | 11 | NOT TESTED |
| E15 | Aurora | P2 | 11 | NOT TESTED |
| E16 | Embers | P1 | 11 | NOT TESTED |
| E17 | Bubbles | P1 | 11 | NOT TESTED |
| E18 | Underwater | P2 | 11 | NOT TESTED |
| E19 | Magic Dust | P2 | 11 | NOT TESTED |
| E20 | Digital Rain | P2 | 11 | NOT TESTED |
| E21 | Desktop Pets | P3 | 12 | NOT TESTED |
| E22 | Living Nature | P3 | 12 | NOT TESTED |
| E23 | Blooming Mai | P2 | 12 | NOT TESTED |
| E24 | Butterflies | P3 | 12 | NOT TESTED |
| E25 | Miniature World | P3 | 12 | NOT TESTED |
| E26 | Vietnamese Tet | P1 | 13 | NOT TESTED |
| E27 | Mid-Autumn | P2 | 13 | NOT TESTED |
| E28 | Christmas | P2 | 13 | NOT TESTED |
| E29 | New Year | P2 | 13 | NOT TESTED |
| E30 | Halloween | P2 | 13 | NOT TESTED |
| E31 | Valentine's Day | P2 | 13 | NOT TESTED |
| E32 | Birthday | P2 | 13 | NOT TESTED |
| E33 | Window Trail | P2 | 14 | NOT TESTED |
| E34 | Focus Glow | P1 | 14 | NOT TESTED |
| E35 | Window Ripple | P2 | 14 | NOT TESTED |
| E36 | Particle Dissolve | P2 | 14 | NOT TESTED |
| E37 | Magnetic Snap | P2 | 14 | NOT TESTED |
| E38 | Elastic Window | P3/POC | 14 | NOT TESTED |
| E39 | Spring Animation | P3/POC | 14 | NOT TESTED |
| E40 | Smooth Resize | P3/POC | 14 | NOT TESTED |
| E41 | Workspace Transition | P3/POC | 14 | NOT TESTED |
| E42 | Cursor Trail | P1 | 15 | NOT TESTED |
| E43 | Click Ripple | P1 | 15 | NOT TESTED |
| E44 | Particle Attraction | P1 | 15 | NOT TESTED |
| E45 | Cursor Spotlight | P1 | 15 | NOT TESTED |

## Specific cross-cutting checks

E01/E02/E03/E04/E06 must each demonstrate accumulation, slow/fast movement, occlusion, falling from ledge, resize, minimize/restore, close/reuse and capped cleanup (T04–10). E02 whole blossom and loose petal tested independently, Vietnamese visual identity verified from reference assets. E26 composition validates shared budget. E10 flashing off by default; E20 synthetic glyphs. E33/E36 geometry-only. E38–E41 separate POC approval before changing status to planned. Dynamic Effects (DYN-01–04) and Studio (STD-01–04) require independent acceptance, not counted in 45.

## Sign-off template

- Scope/phase: TBD
- Build and test environment: TBD
- Included effect IDs / deferred IDs: TBD
- Gates and evidence: TBD
- Failed/blocked/not-tested items: TBD
- Security findings and residual risks: TBD
- Benchmark deltas / hardware: TBD
- Known compatibility limitations and fallback: TBD
- Rollback and migration tested: TBD
- Maintainer decision: pending

PASS requires executed evidence. A blocked mandatory gate prevents claiming release-ready for affected scope. A user may approve deferral or narrowed scope, recorded explicitly; no agent may silently waive it.


## Event themes (Phase 16)

The TH-AC-01…10 rows are in [26-EVENT-THEMES.md](26-EVENT-THEMES.md#acceptance), with their evidence. Status on 2026-12-19:

- TH-AC-01…09 PASS (`scripts\build.ps1`, unit tests).
- TH-AC-10 PASS for memory: 130 MB peak, see [results](../benchmarks/event-themes.md).
- On-screen pacing for themes NOT TESTED: the session was locked during the run.
