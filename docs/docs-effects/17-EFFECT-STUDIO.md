# 17 — Effect Studio

A P3 native editor for authoring and composing approved effect descriptors. Basic settings in 18 are required earlier; full editor is not a P0 dependency. Reuse simulation/renderer; preview must be isolated from production desktop effects.

## STD-01: UX

Provide live bounded preview in a Velora-owned viewport with synthetic windows, taskbar, pointer and drag/resize demonstration. No capture or actual window manipulation. Draft changes apply to preview; Apply commits validated config, Cancel reverts, Reset restores built-in defaults, Duplicate creates user preset, Import/Export round trip. Preview stops when hidden. Show quality estimate as estimated until measured; display active constraints and unsupported controls.

| Group | Fields |
|---|---|
| Particle | type, texture, size range, density, spawn rate |
| Appearance | color, opacity, brightness, glow |
| Movement | fall/rise speed, rotation, turbulence |
| Physics | gravity, friction, restitution, drag |
| Wind | direction, speed, variation |
| Collision | windows, taskbar, screen edges |
| Surface | capacity/depth, adhesion, scatter, melt |
| Lifetime | age, fade, melt, decay |
| Cursor | attraction/repulsion, radius, strength |
| Rendering | quality, frame cap (30/60/120/144/180/240 where supported), anti-alias |
| Scope | monitor selection, app exclusions |
| Rules | time/trigger/condition references |
| Preset | duplicate, reset, import/export, version |
| Composition | enabled approved effect layers, blend/priority |
| Preview | sample scene, lifecycle mock, test budget |

## STD-02: Versioned schema (illustrative, not repository schema)

```json
{
  "schemaVersion": 1,
  "id": "user-golden-mai",
  "name": "Golden Mai — subtle",
  "layers": [
    {
      "effectId": "E02",
      "enabled": true,
      "params": {
        "density": 0.35,
        "opacity": 0.75,
        "fallSpeed": 0.4,
        "windStrength": 0.2,
        "accumulation": true,
        "cursorInteraction": false
      }
    }
  ],
  "render": { "fpsLimit": 60, "quality": "balanced" },
  "scope": { "monitorMode": "all", "appExclusions": [] }
}
```

Explicit schema per descriptor with units, ranges, default, type and allowed feature references; normalized controls map to actual validated values. Reject unknown unsafe properties, incompatible effects and future unsupported major versions with error; no silent reinterpretation. Built-in IDs immutable; imported IDs namespaced or regenerated to avoid overwrite. Implement migrations with round-trip tests and backup. Strict limits proposed: JSON <= 256 KiB, nesting <= 16, layers <= 8, string <= 256 chars, no NaN/Infinity, no recursive references. Engine-wide limits cannot be raised through presets.

## STD-03: Custom textures

Initially allow built-ins only. Later optional raster asset import after decoder/format review, bounded encoded bytes, width/height, decoded byte multiplication checked, total atlas budget, ignore metadata unless needed, no SVG external references, remote URL, shader or executable. Copy approved texture into managed storage using generated content ID, not arbitrary path. Reject traversal, absolute paths, link escapes, archives or oversized decode; keep provenance/license. Export references or a separately approved safe asset package format; JSON-only exports must warn if referenced asset absent. No shell launch, process execution or dynamic library loading.

## STD-04: Composition and testing

Validate every layer before changing active config; atomic swap after successful allocation, keep last-known-good state on failure. Shared global budgets and suppression policy override layers. Preview shares resource ceiling with desktop runtime or temporarily suspends it; no duplicate unbounded renderer. Test deterministic preview, import/export and schema migration, corrupted/future/oversize input, missing texture, NaN, traversal and simultaneous layers at cap, Cancel/Apply, crash during save, and accessibility. See 20 and 23.

