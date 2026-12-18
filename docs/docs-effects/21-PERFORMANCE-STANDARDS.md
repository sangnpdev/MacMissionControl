# 21 — Performance standards

Performance is a feature gate. Numbers below are **proposed targets**, not measurements or unconditional guarantees. Establish baseline before implementation and agree budgets with maintainer using actual Windows hardware.

## PERF-01: Target budgets

| Metric | Proposed target / rule |
|---|---|
| Effects disabled | No simulation/present, no dedicated active polling, near-zero incremental CPU; resources released |
| Basic preset memory | <50 MB incremental private bytes (define MB as decimal for report); track working set and GPU memory too |
| Basic preset CPU | <1–2 percentage points incremental total logical-CPU-normalized usage on stated reference machine |
| FPS | selectable 30/60/120/144/180/240 only where supported; cap at monitor/quality/power limit |
| Frame budget | 33.33 ms at 30; 16.67 ms at 60; 8.33 ms at 120 |
| GPU | establish adapter-specific budget; report 3D/composition busy and memory separately |
| Overview | no functional regression, proposed p95 latency/frame-time relative growth <=5% and <=2 ms frame-time absolute (both until refined) |
| Input | no dropped/intercepted events; measure representative latency where feasible; no material regression |
| Startup | minimal extra overhead; lazy init, measure baseline and effect-off startup |
| Leakage | no unbounded process/GPU/handle growth or residual effect runtime after stop |
| Network | zero network attributable to offline presets |

Frame time budget refers to display interval, not permission to spend full interval in effects CPU/GPU. Report missed deadlines and p50/p95/p99 rather than FPS alone. Normalize CPU as process CPU seconds/(elapsed seconds * logical CPU count)*100, and document if tool uses other denominator; compare same denominator. Memory delta = enabled minus baseline under matched scenario. GPU counters depend on adapter/tool, do not compare incompatible definitions.

## PERF-02: Resource and quality policy

Initial candidate caps in 05/08; cap all emitters/deposits/entity graphs, atlas dimensions, rule layers, event queues and per-step work. Budget admission on enable/import; if many monitors or layers, scale globally not independently without limit. Profile CPU and GPU bottlenecks; prefer lowering spawn, deposit detail, glow/shader and entity counts before reducing FPS, then suspend if pressure persists. Use hysteresis and cooldown to avoid oscillation. Manual high quality never overrides hard safety caps. Battery saver selects lower frame cap/density; fullscreen/lock/off stop present. Avoid busy waiting, allocation churn, readback, per-particle COM objects and full-scene enumeration on every frame.

## PERF-03: Benchmark procedure

1. Record commit, release build, OS/build, GPU/driver, CPU/logical count, RAM, power mode, display topology/resolution/scale/refresh, tool names/versions, preset settings and particle caps. Use authorized synthetic windows and identical actions.
2. Run baseline original build and feature-off build; then effect-on (E01/E02/basic and worst approved combination). Same display, app count, input script, background load and power. Warm up proposed 30 s, sample 120 s, at least 3 repetitions; randomize/interleave order where practicable.
3. Scenarios: idle desktop (off/on); 10/50/100 fixture windows; overlap and move/resize; rapid overview open/close; multi-monitor mixed DPI/4K; fullscreen; lock/sleep; repeated enable-disable (e.g. 100 cycles); stress 1 h+ with scene churn, longer soak before release. Include normal and low-power hardware.
4. Collect CPU, private bytes/working set, handle/thread count, GPU activity/memory, present intervals, frame-time percentiles, dropped frames, event queue depth, simulation time, particle/deposit counts, startup and overview latency. Candidate tools: Windows Performance Recorder/Analyzer, ETW/PresentMon, process counters; validate available versions and collection scope. No capture of private content.
5. Preserve raw results, methodology, aggregate and uncertainty. Use paired deltas; report median across trials and worst case. Do not cherry-pick favorable numbers. Check after disable and cooldown for residual resources.
6. Compare against agreed targets and record PASS/FAIL/BLOCKED/NOT TESTED. Investigate failures before proceeding. Do not fake measurements if no Windows runner, unsupported counter or limited hardware.

## Measurement report template

| Scenario/build | Trials | CPU delta pp | Private MB delta | GPU metric | Frame p95/p99 | Overview delta | Handles | Status | Evidence |
|---|---:|---:|---:|---|---|---|---|---|---|
| Placeholder only | TBD | TBD | TBD | TBD | TBD | TBD | TBD | NOT TESTED | TBD |

Add hardware/environment and raw artifact location, known noise and limitations, changes since baseline, budget decision, follow-up and owner. Baseline regressions are not excused by passing effect-on target; both feature-off and feature-on must meet existing behavior gates.

