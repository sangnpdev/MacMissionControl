# 01 — Mandatory rules

These requirements override conflicting implementation suggestions in all other documents. Existing repository instructions and user-authorized scope also apply. Escalate conflicts instead of weakening a rule.

| ID | Binding requirement |
|---|---|
| M-01 | Preserve current Mission Control behavior, design language, gestures, shortcuts, animation, startup, settings and window management. No gratuitous redesign or unrelated refactor. |
| M-02 | Audit actual source, dependencies and baseline before production implementation. Do not invent file paths, APIs, measurements, scan results or existing architecture. |
| M-03 | Native Windows path; no Electron/WebView engine, DLL injection, foreign-process patching, DWM/Explorer hooks or unsupported shell manipulation, drivers or system-file modification. Supported event observation is allowed after review. |
| M-04 | Normal-user operation; no Administrator, privilege bypass, secure desktop access or protected-content workaround. |
| M-05 | Overlay never accepts focus, blocks user input, changes real application Z-order, steals shortcuts or moves/resizes unrelated applications to produce an effect. |
| M-06 | No application-content capture, OCR, keylogging, click history, process memory inspection or persistence of raw activity. Minimum geometry and transient input signals only; no telemetry or undisclosed network traffic. |
| M-07 | Use one managed effect lifecycle and reusable renderer/simulation services. Reuse verified existing window tracker where compatible; avoid duplicate hot hooks, polling or graphics stacks. |
| M-08 | Never run simulation or render loop when effects disabled. Coalesce events; no busy-wait or unbounded work, queues, particle counts, deposits, entities, textures or logs. |
| M-09 | Keep rendering and physics off latency-sensitive overview/UI work. Bound synchronization; no blocking GPU waits on UI thread. |
| M-10 | Handle overlapping, minimized, destroyed, resized, cloaked and inaccessible windows; monitor/DPI changes, desktop switches, display lock, sleep/resume and GPU loss safely. Unknown state means suppress affected effects, not guess. |
| M-11 | Respect Reduce Motion, accessibility, fullscreen policy, application exclusions, quiet/focus mode and battery/resource constraints. Thunderstorm flashes disabled by default; no unsafe strobing. |
| M-12 | Presets are strictly validated, versioned, declarative data, never executable scripts or arbitrary shaders; bounded resource imports and path handling. |
| M-13 | Golden Mai E02 is P0; E02/E03/E04 distinct original/licensed images and material profiles. No recolor-only substitutes. |
| M-14 | Render only over permitted surfaces/regions. Correct clipping and occlusion take precedence over visual completeness; fail hidden if uncertain. |
| M-15 | POC-only E38–E41 cannot be claimed implemented without feasibility evidence and separate approval. Real window contents must not be captured even for dissolve/trails. |
| M-16 | Tests, security review and paired performance measurements accompany each phase. Mark absence of execution as NOT TESTED, not PASS. |
| M-17 | Do not claim a fixed CPU/RAM target was achieved without a reproducible measurement. If targets fail, report and propose quality reductions or explicit scope decisions. |
| M-18 | Default offline functionality; optional live weather requires explicit opt-in, disclosed provider and data minimization. |
| M-19 | Settings migration preserves existing user data; safe defaults, version checks and transactional writes. No global replacement of names or identities. |
| M-20 | Every effect is independently configurable subject to a master disable and shared budgets. Master disable always overrides automation. |

## Failure rules

On stale geometry, hide dependent visuals until a fresh snapshot. On device loss, stop presenting and recover with bounded attempts; on repeated failure keep disabled and show actionable status. Never reconfigure Windows to force an unsupported feature. A crash or resource exhaustion must not become an overview failure; if same-process architecture cannot guarantee sufficient containment, evaluate an isolated native worker during audit, with explicit IPC and cost review.

## Engineering process

Small reviewable diffs, no destructive Git operations, no unrelated dependency upgrades, no secrets in logs, no installer/startup modifications without authorization. Maintain original behavior when feature flags are off. Prefer deterministic tests over purely visual claims. Record exceptions as blocked items; only the maintainer can alter scope or change a binding rule.

