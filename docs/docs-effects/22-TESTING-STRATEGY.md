# 22 — Testing strategy

Testing occurs at every phase, not only at release. Reuse repository framework after audit. Unit tests may run cross-platform for pure physics/config; Windows integration and GPU behavior require a supported Windows environment. No test results claimed.

## TST-01: Layers

- Unit: math, fixed-step, spawn caps, surface deposition/melting, swept collision, interval subtraction, deterministic material differences, rule priority, schema validation, state transitions and generation checks.
- Property/fuzz: random finite/nonfinite inputs, coordinate overflow, mixed DPI bounds, occlusion interval invariants, malformed JSON, huge dimensions, cyclic refs, event storms; never panic/allocate unboundedly.
- Integration: native target lifecycle, click-through/focus, rendering, Win32 window events, session/power, settings persistence, overview adapter and worker failure if relevant.
- Visual: deterministic synthetic scene with fixed seed/time, reference frames and videos under authorized test data, perceptual checks with tolerances and manual review. Verify actual asset identity rather than only colors. Pixel exact comparison not assumed across GPU/drivers.
- Performance/stress: 21 protocol and 23 gate.
- Security/accessibility: 20 threat table, M-11, no network when off, no captures, safe input and import.
- Regression: before/after current overview, settings and hotkeys on same commit baseline.

## TST-02: Case matrix

| Test ID | Scenario | Observable result |
|---|---|---|
| T01 | Master toggle off/on/off, rapidly repeated | no active loops/off resources; no stale reappearance |
| T02 | Alpha overlay across dark/light apps | transparent, no focus/taskbar/Alt-Tab entry |
| T03 | click, drag, scroll, keyboard, touch/pen if supported | underlying app receives unchanged input |
| T04 | snow growth, cap and melt | visible irregular bounded bank, melts |
| T05 | mai/đào/Sakura compare | distinct sprites, full/petal variants where specified, independent motion |
| T06 | botanical/leaves deposit | discrete scatter, no flat bank |
| T07 | slow/fast move, lower ledges | local persistence, bounded shedding and recollision |
| T08 | overlap/excluded foreground | no painting/deposition through blockers |
| T09 | resize/min/restore/max/close & reused HWND | correct revalidation, no ghost/old deposits |
| T10 | taskbar hide/show/move | geometry correct, no invisible collision |
| T11 | 2+ monitors mixed DPI/negative origin, unplug | proper scaling/clipping, no seam duplicates |
| T12 | virtual desktop switch, elevated/unusual app | hide uncertain, no cross-desktop leak |
| T13 | fullscreen/lock/UAC/sleep/resume | hide and resume only when eligible, no bursts |
| T14 | rapid overview transition and concurrent off | no overlay artifact, regression gates pass |
| T15 | GPU device loss, resize failure | hide, bounded recovery/off, overview unaffected |
| T16 | import oversized/malformed/traversal/nonfinite | reject safely, last config intact |
| T17 | rule conflict, manual override, fake clock | deterministic priority; no missed burst replay |
| T18 | battery, Reduce Motion, storm flash default | effective policy overrides user/rules appropriately |
| T19 | repeated activate/disable, 1h+ stress | bounded resources/queues, metrics before/after |
| T20 | offline and weather opt-in/out/malformed response | no unsolicited traffic; safe fallback |
| T21 | preview/apply/cancel/reset and migration | state isolated, settings preserved |
| T22 | injected engine/worker fault | no overview failure; fault status and hide |
| T23 | each E01–E45 AC | planned tests pass; POC-only feasibility dispositions |
| T24 | all existing overview tests and manual fixtures | no functional/UI regression |

## TST-03: Fixture and evidence conventions

Synthetic windows of known bounds, z-order, DPI, motion and lifecycle; no real personal application screenshots, text or raw input logs. Record test environment, seed, config, before/after state, expected vs actual, command, outcome, path to authorized logs/video and failure reproduction. For unsupported environment record BLOCKED vs NOT TESTED accurately. Every effect's catalog AC maps to T23 and applicable common tests. For POC-only, record research result as feasible / limited / unsupported / blocked; not counted as released. Do not count proposed tests as executed.

## TST-04: Phase report

| Requirement/test | Build/commit | Environment | Expected | Actual | Status | Evidence | Follow-up |
|---|---|---|---|---|---|---|---|
| Placeholder | TBD | TBD | TBD | TBD | NOT TESTED | TBD | TBD |

Review flakiness (repeat, don't blindly retry), baseline failures, new warnings, resource counters, unresolved issues. Stop advance on failure of mandatory gate. If test blocked, document exact constraint and required next step; maintainer may narrow scope but not label as pass.

