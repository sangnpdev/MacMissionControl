# 24 — Implementation roadmap

16 phases preserve dependencies; priorities express importance, not permission to implement out of order. P0 effects come before later feature families where dependencies permit. Each phase requires a reviewed plan, scoped changes, evidence, regression, security and performance checks. Do not implement all effects in one pass.

| Phase | Work | Exit condition |
|---|---|---|
| 00 Specification | confirm 27 docs, 45 IDs, scope and rules | maintainer reviews spec, outstanding decisions listed |
| 01 Architecture Audit | read-only source mapping, API verification and baseline | 02 completed or blockers recorded; plan reviewed |
| 02 Technical POC | isolated native alpha overlay, input, geometry, occlusion, multi-monitor, overview suppression | REN-05 evidence, candidate selected, production integration approved |
| 03 Effects Foundation | manager, lifecycle, config, bounded channels, GPU backend | M-05/M-08, T01–03/T15/T22 basic pass |
| 04 Particle & Physics | pools, deterministic simulation, wind/rotation/materials | PAR/PHY unit and budget evidence |
| 05 Collision & Surface | visible edges, taskbar, deposit, movement, cleanup | T07–12, bounded occlusion and lifecycle |
| 06 Winter Snow | E01 signature end-to-end plus minimal native controls | E01-AC, G02–G10, tested overview integration |
| 07 Seasonal | E02, E03, E04, E06 (P0) then E05 (P1) | distinct assets/profiles, per-effect AC, all seasonal tests |
| 08 Ambient | E13/E14 (P0), E16/E17 (P1), then E15/E18/E19/E20 (P2) | each planned AC, shared budget and visual review |
| 09 Weather | E07/E08 (P1), then E09–E12 (P2) | water/frost material evidence, accessibility |
| 10 Festive | E26 (P1), then E27–E32 (P2) | composition and bounded bursts, safe dates |
| 11 Motion & Cursor | E34/E42–E45 (P1), E33/E35–E37 (P2); E38–E41 research only | no capture/input changes; separate POC report |
| 12 Dynamic Effects | declarative rule engine, scheduling, context, optional weather separately approved | DYN tests and priority/safety |
| 13 Living Desktop | E23 (P2), E21/E22/E24/E25 (P3) | bounded entities/animation and local anchors |
| 14 Effect Studio | preview, editor, validated layers, import/export | STD/UX/SEC evidence |
| 15 Final Quality | full release matrix, stress, security, benchmarks, compatibility and documentation | all released gates pass, deferred scope explicit |
| 16 Event Themes | 71 themes as data, lunar calendar, E46–E57, personal dates, banner, Decorate mode ([26](26-EVENT-THEMES.md), ADR-016/017) | TH-AC-01…10; unit tests pass; RAM < 200 MB measured |

Phase 03 includes lifecycle/overview suppression from first enabled runtime; phase 06 is first candidate user-facing release if all gates pass. Basic effect settings and accessibility are incremental, not postponed to Studio. Split phases into reviewable increments. After P0 in phase 07, E13/E14 can be prioritized before E05 if maintainer chooses; avoid delaying P0 due to unrelated P1/P2 polish. Full P3 studio and entities are optional long-term delivery, not prerequisites to snow/mai.

## Priority register

- P0: shared foundation, GPU overlay, physics, collision, surface deposition; E01 E02 E03 E04 E06 E13 E14.
- P1: E05 E07 E08 E16 E17 E26 E34 E42 E43 E44 E45.
- P2: E09 E10 E11 E12 E15 E18 E19 E20 E23 E27 E28 E29 E30 E31 E32 E33 E35 E36 E37, Dynamic Effects.
- P3: E21 E22 E24 E25, Effect Studio; E38 E39 E40 E41 POC only.
- Phase 16 (user request 2026-12-19): E46–E57 and the event themes, Decorate mode.

## Execution gates

Before phase: read requirements and relevant audit findings, show design/affected paths, existing services reused, risks, dependencies, test/benchmark and rollback plan, request approval for scope expansion. During: small diffs, feature flag off by default, preserve user changes, build/tests with factual results, no unrelated refactor. After: compare baseline, verify gates in 23, record residual limitations and next phase. If unsupported API or unavailable Windows hardware blocks validation, stop affected work and request explicit decision; do not replace a feasibility gap with DLL injection, capture or undocumented behavior.

## Rollback strategy

Feature-off returns original overview behavior. Preserve backward-compatible settings with backup/migration; remove only effect-owned resources. Prefer reversible isolated commits; never reset unrelated user edits or force-push. Roll back a failing phase using authorized repo workflow; preserve evidence and root-cause notes. A rollback is not a test pass.

