# 03 — Shared system architecture

**PROPOSED:** names and interfaces are conceptual, not verified Velora modules. Adapt to existing conventions after 02.

```text
Existing Velora core / lifecycle / settings
  -> verified window + monitor + session services
  -> Effects Manager (policy, effective config, lifecycle)
     -> immutable geometry snapshots + transient event stream
     -> bounded simulation: particles / physics / collision / surfaces
     -> animation / lighting / entities / rule evaluation
     -> render packets -> shared GPU backend -> overlay targets
     -> metrics + status (local, aggregate)
  -> Overview integration: suppression token + transition barrier
```

## Contracts (ARC-01–05)

- ARC-01: Window service produces stable logical identities (handle plus observed generation), visible bounds, Z-order, desktop/monitor state, timestamps and revision. No title or content required. Immutable snapshots cross thread boundaries. Unknown fields explicitly represented.
- ARC-02: Effects Manager owns configuration, state transitions, cancellation and budgets. All effects register descriptors (ID, capabilities, default params, resource costs, asset metadata). Preset selection instantiates shared emitters/materials, not separate render loops.
- ARC-03: Fixed-step simulation consumes snapshots and coalesced motion/resize events; renderer consumes immutable render packets tagged snapshot revision. No synchronous callbacks into overview under locks.
- ARC-04: Renderer owns graphics resources on appropriate device/target thread. Use bounded communication (latest-wins snapshots/packets; preserve destroy/lock/disable controls through reliable control path). Abort stale packets; avoid queues accumulating under slow GPU.
- ARC-05: Config distinguishes stored user intent from effective policy. Master off, session safety and overview suppression override rules. Use monotonic clock for physics, wall clock only for calendar schedules. No wall-clock jumps integrated as physics time.

## Lifecycle

```text
Disabled -> Starting -> Running -> Suspended -> Running
               |          |            |
               +----------+------------+--> Stopping -> Disabled
                          +--> Faulted -> bounded retry OR Disabled
```

Starting allocates only required resources, validates snapshot and establishes overlay before visibility. Suspension hides overlays, freezes simulation by default, stops presenting and expires transient input; retain capped state only where safe. Lock/desktop unknown clears or isolates stale state. Disable cancels producers, detaches listeners owned by module, hides overlay first, drains bounded relevant work, destroys graphics resources on correct owner, then releases state. A late asynchronous completion must never resurrect disabled overlays; use generation tokens.

## Components

| Component | Ownership | Failure response |
|---|---|---|
| Window/monitor adapter | Existing service when compatible | invalid snapshot -> hide |
| Particle engine | pools and emitters | drop new nonessential particles |
| Physics | deterministic fixed-step integration | discard invalid state |
| Collision/surface | visible segments, material stores | hide/rebuild affected surface |
| Motion/cursor | bounded short-lived events | expire or skip |
| Entity engine | local finite state machines | cap/evict idle entities |
| Rule engine | bounded declarative evaluation | disable invalid rule, keep safe intent |
| Renderer | targets, buffers, shaders, assets | suspend and bounded recovery |
| Preset/Settings | schema and persistence | retain last known-good config |
| Performance manager | counters, quality policy | degrade then suspend |

## Integration and migration

Evaluate one native target per monitor versus other supported techniques in 04; choose based on POC. A shared device only if it does not delay overview or conflict with ownership; separate device or native worker may be justified by measured containment or latency. Use documented APIs and safe Rust wrappers where possible. Centralize unsafe FFI invariants, validate lengths, handles and COM lifetimes. Keep feature flag off by default; existing settings unaffected. No app-wide identity changes. Record decisions and test contracts rather than treating this sketch as source truth.

