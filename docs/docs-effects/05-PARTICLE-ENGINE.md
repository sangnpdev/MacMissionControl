# 05 — Particle engine

## PAR-01: Shared model

A particle is a compact runtime record: emitter/material ID, position and previous position, velocity, orientation/angular velocity, size, opacity, age/lifetime, deterministic random seed, optional surface binding, and render variant. Store coordinates in chosen scene space with explicit units. Prefer compact arrays/pools (SoA or AoS based on profiling), reuse slots with generation counters, and maintain bounded spawn/death lists. Avoid individual Windows objects per particle.

Emitter parameters include shape (screen edge, region, point, surface), spawn rate (particles/s), burst cap, velocity/size/lifetime ranges, texture variant weights, tint/alpha, material response and scope. Reject nonfinite, negative where invalid, inverted or excessive values. Effects register emitter descriptors; layered presets share global budgets. Seed deterministic simulations for tests; runtime seeding may vary.

## PAR-02: Update sequence

1. Read effective configuration and latest valid scene snapshot.
2. Admit new particles under per-emitter, per-monitor and global limits.
3. Integrate fixed dt with forces (06), retain previous positions.
4. Sweep for collisions (07), transfer deposits to surfaces (08) as needed.
5. Update age, rotation, opacity and lifecycle; recycle expired/out-of-range records.
6. Produce bounded render packet; interpolate visual positions only if needed.
7. Emit counters (live/spawned/dropped/expired/deposited) as aggregate diagnostics.

Spawn accumulator: carry fractional rate * dt between steps, floor to integer, cap burst and discard surplus debt when throttled. Do not spawn a backlog after sleep. Cap lifetime and bounds/overscan; free off-screen particles except explicitly bounded cross-monitor transitions. Layer changes fade or reset with bounded transition overlap; master off stops immediately.

## PAR-03: Material variants

Snow: drifting flakes, deposit mass; flowers: full bloom and petal sprites with flutter and sparse discrete deposits; leaves: larger varied sprites, rotation and sliding; rain: streaks/splashes/droplets; hail: bouncing; fireflies: soft pulsing; stars: points/streaks; bubbles: rising and pop; confetti: lightweight color/rotation. No arbitrary shaders or scripted emitters from imported presets. Each effect documents composition and caps.

## PAR-04: Budget

Initial numerical tuning is PROPOSED and must be profiled: start at 512 active particles/1080p monitor for basic snowfall, max 2,048 per monitor and 4,096 globally; bound bursts (e.g. 128/step global), deposits separately. Adaptive quality scales spawn rate first, then expensive visuals and FPS. Clamp profile overrides to tested hard limits, never trust import limits. Degrade gracefully under load. See 21 for targets.

## Tests

Seeded reproducibility, spawn fraction, zero density, invalid inputs, age independent of render FPS, long run pool reuse, max cap, burst overflow, transition, removal on disable and no allocations rising with elapsed time. Benchmark update and batch generation separately; verify particle positions finite and render packets bounded.

