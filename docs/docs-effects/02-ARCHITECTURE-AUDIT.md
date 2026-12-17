# 02 — Architecture audit (read-only)

**Current status:** NOT STARTED. This specification was prepared without access to the Velora source tree. All categories below are investigation tasks, not findings.

## A-01: Inventory

Read applicable AGENTS.md instructions, README, workspace manifests, lockfiles, build scripts, entry points and CI. Record commit hash, clean/dirty status, target platforms, Rust toolchain, feature flags, license obligations and actual package/executable names. Do not modify the working tree or disclose secrets. Respect existing local changes.

## A-02: Trace current lifecycle

Identify actual initialization, tray, settings, hotkeys, overview entry/exit, animation completion, shutdown, session/power handling and error boundaries. Trace call paths with file:line/symbol evidence. Determine thread ownership and message loop structure, shared locks and channel backpressure. Identify safe points to suppress effects before overview first frame and restore after the final transition.

## A-03: Window services

Locate window discovery, event subscriptions, Z-order, bounds, DPI context, monitor enumeration, taskbar handling, virtual desktop filtering, fullscreen detection and exclusion policies. Assess stale handle reuse, cloaking, child/tool/owned windows, overlay self-filtering, mixed DPI and protected/elevated windows. Mark each data field available / missing / uncertain; prefer adapters to duplication.

## A-04: Graphics

Identify actual renderer and swapchain/device ownership, alpha format, composition target, GPU scheduling, frame clocks and device recovery. Investigate whether reusable resources or a dedicated composition target are compatible; do not force Direct3D 12, GPUI or other dependencies. Determine whether render thread can be shared without contention. Record supported Windows builds and API documentation references (official vendor docs, URLs and review dates), including limitations of overlay/input transparency, occlusion, virtual-desktop visibility, and DWM bounds.

## A-05: Settings, privacy and resources

Locate config serialization, migrations, AppData, installer/AppUserModelID, shortcuts and startup paths. Identify logs and existing crash reporting, asset loading, licenses, unsafe Rust/FFI and dependency trust boundaries. Do not collect user data or scan unrelated directories. Record tests, benchmark harnesses and gaps.

## A-06: Baseline before implementation

Build using repository-approved instructions, run existing test suite and record failures as pre-existing only if reproduced. On supported Windows hardware, capture disabled/overview-only idle, overview open/close latency, frame timing, CPU normalized to logical processors, process private bytes/working set, GPU utilization, GPU memory, handle counts and input behavior. Use protocol in 21. Record tool version, build profile, hardware, display layout, DPI/refresh, OS build, power profile, scenario, repetitions and raw result path. If Windows runner unavailable, mark blocked; never derive performance from non-Windows compilation.

## Deliverable template (store evidence in existing project conventions)

| Area | Actual file/symbol | Observation | Evidence/command | Status | Reuse/decision | Risk |
|---|---|---|---|---|---|---|
| Example placeholder, not finding | TBD | TBD | TBD | NOT TESTED | TBD | TBD |

Also provide:
- architecture map of verified components and data flow;
- baseline measurement table and raw artifact locations;
- API feasibility matrix with official references and POC requirements;
- prioritized risks, unresolved questions and minimum integration diff;
- candidate design and alternatives, including why rejected;
- proposed file changes, test plan, rollback strategy and phase boundary.

## Gate

No production code until the audit is complete enough to verify relevant assumptions, baseline collected or explicitly waived by user, and architecture plan reviewed. A POC may test a missing capability after audit approval; it must not alter production behavior. Unsupported or unverified capabilities remain blocked. Never substitute guessed repo names or sample metrics for evidence.

