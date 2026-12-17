# 06 — Physics engine

**PROPOSED formulas:** stylized simulation in physical pixels/second, not a claim of realistic fluid mechanics. Use tested per-material units and deterministic seeds.

## PHY-01: Time integration

Use monotonic fixed timestep h (candidate 1/60 s). Accumulate elapsed active time, cap elapsed input (candidate 100 ms) and catch-up steps (candidate 4); drop excess and record count. Render interpolation alpha = accumulator/h clamped to [0,1]. Reset accumulator on resume, device rebuild and topology invalidation. No time catch-up after sleep. Integrate using semi-implicit Euler:

```text
a = gravity + wind_force + turbulence + cursor_force
v_next = clamp_length((v + a*h) * exp(-drag*h), max_speed)
p_next = p + v_next*h
omega_next = damp(omega + angular_accel*h)
theta_next = wrap(theta + omega_next*h)
```
All parameters finite with bounded magnitude. Wind target velocity can be approached via k*(wind_velocity-v), with bounded k; turbulence is coherent seeded noise sampled in space/time. Treat DPI conversion consistently. Low-density ambient particles may use analytic paths.

## PHY-02: Materials

| Material | Relative gravity | Drag/rotation | Collision response |
|---|---|---|---|
| Snow | low | high drag, sway | settle/melt, shed |
| Golden Mai whole flower | medium-light | broad flutter, moderate spin | discrete deposit, scatter |
| Golden Mai petal | light | high drag, irregular flutter | settle/slide, scatter |
| Peach Blossom | light | distinct narrow flutter | sparse settle, easy release |
| Sakura | light | pronounced oscillation | settle, drift/release |
| Autumn leaf | medium | broad tumble | slide, stack, scatter |
| Rain | high | aligned streak | splash and droplet |
| Hail | high | low drag | bounce, friction, expire |
| Bubble | negative effective gravity | soft wobble | bounce/pop |
| Ember | upward drift | turbulence | fade, no deposit |

Choose calibrated ranges via reference scenes; no identical flower profiles merely re-colored. Provide speed, wind, gravity and density sliders mapped to validated numerical ranges, not unbounded forces.

## PHY-03: Contact and motion

For surface normal n pointing outward and relative velocity u = particle_velocity - surface_velocity, if dot(u,n) < 0 use u' = u - (1+e)*dot(u,n)*n, with restitution e in [0,1]. Damp tangential component by bounded friction, then add surface velocity. For settled materials transfer to surface-local state. Sweep first hit rather than endpoint only; use contact epsilon, maximum impacts/step (candidate 2) and deterministic tie-break. Avoid permanent jitter by resting thresholds and bounded lifetime.

When a surface accelerates, apply release threshold using estimated velocity/acceleration in physical units, smoothed and capped; resize/teleport classified separately to avoid explosive forces. Detached deposits inherit bounded surface velocity plus gravity/wind and reenter free pool if room. Cursor influence uses distance falloff within radius, softened near zero, capped acceleration and ephemeral position; never block events or store history.

## Verification

Fixed-step equivalence at 30/60/120 render FPS; gravity direction; bounce energy with e <= 1; no NaN at coincident cursor; high-speed tunneling case; cap after clock jump; fast drag releases some but not all deposits based on tuned threshold; slow drag retains; material-specific motion reviewed via side-by-side fixture.

