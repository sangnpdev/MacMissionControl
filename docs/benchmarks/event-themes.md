# Event themes — benchmark results

- Date: 2026-12-19
- Branch: `feature/seasonal-events`
- Command: `benchmarks\effects-bench.ps1 -SampleSeconds 12`. The script now includes five theme scenarios; leave them out with `-NoThemes`.
- Machine: AMD Radeon 780M (integrated) and two monitors (`m0`, `m1`).

**Caveat: the Windows session was locked during the run** (LogonUI was running, so nobody was at the desk).

- The CPU, memory, thread and work figures below are valid.
- The per-monitor frame counts from the swap chains read 0 (`UNRELIABLE`), because DWM does not present to a locked desktop.
- On-screen pacing (`on beat`) was therefore **NOT TESTED**. Run the benchmark again on an unlocked, idle desktop to measure it.

| Scenario | CPU % (all cores) | Private MB (peak) | Working set MB (peak) | GPU 3D % | Threads | Loop FPS | Work mean / max ms |
|---|---|---|---|---|---|---|---|
| Effects OFF (idle) | 0 | 61.23 | 43.77 | 0 | 25 | — | 0 / 0 |
| E01 Winter Snow (60 FPS) | 0.824 | 130.18 | 112.95 | 3.58 | 42 | 60.1 | 1.82 / 39.79 |
| E01 + E02 Golden Mai (60 FPS) | 0.846 | 119.5 | 98.32 | 3.69 | 42 | 60.0 | 1.74 / 6.14 |
| E01 + E02 Golden Mai (120 FPS) | 1.547 | 121.5 | 101.75 | 7.12 | 42 | 120.1 | 1.65 / 16.26 |
| E04 Sakura (60 FPS) | 0.439 | 121.54 | 101.27 | 2.33 | 42 | 60.0 | 1.02 / 5.43 |
| E07 Rain (60 FPS) | 1.33 | 122.89 | 101.46 | 5.2 | 42 | 60.1 | 2.93 / 6.13 |
| Theme `vn-tet-eve` (fireworks + peach blossom) | 0.777 | 123.63 | 100.46 | 4.96 | 42 | 60.1 | 2.0 / 5.25 |
| Theme `int-christmas` + 12 Decorate stickers | 0.84 | 122.98 | 101.09 | 3.81 | 42 | 59.7 | 1.99 / 36.78 |
| Theme `vn-mid-autumn` (lanterns + moon) | 0.81 | 121.92 | 94.82 | 4.36 | 42 | 59.9 | 2.1 / 43.94 |
| Theme `tech-quantum` | 0.54 | 120.53 | 95.2 | 2.48 | 42 | 60.0 | 1.06 / 5.75 |
| Theme `sky-black-hole` | 0.962 | 119.89 | 98.04 | 4.14 | 42 | 60.0 | 2.5 / 75.06 |

## Reading

- **Memory.** Every scenario stays under the 200 MB limit. The highest peak is 130 MB private for plain E01; the themes peak at 119–124 MB.
- **CPU.** The themes cost about the same as the existing effects: 0.5–1.0 % of all cores at 60 FPS.
- **Work max.** Single spikes of 37–75 ms appear in some runs. E01 alone, an effect that predates this phase, shows 39.79 ms. These are probably the first frames after start, when brushes and gradients are made; that has not been verified. Mean work stays at 1–3 ms.
- **Not measured here:**
  - on-screen pacing (see the caveat above);
  - the Decorate editor, which only runs while the user has it open;
  - E57 with music playing.
