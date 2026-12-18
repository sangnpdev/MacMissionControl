# Velora Effects Specification

**Status:** Proposed implementation specification, version 1.0; source code and Windows runtime not inspected.  
**Audience:** Antigravity and Velora maintainers.  
**Scope:** 45 effect ideas: 41 planned, 4 research-only; plus Dynamic Effects and Effect Studio. The product name in this document is Velora; preserve the actual repository/package identity discovered in audit.

## How to use this specification

1. Read this document, 00, 01, 02, 19–25 before changing code.
2. Complete the read-only architecture audit (02) and establish a measured baseline. Record references to actual paths, symbols, commits and tests.
3. Propose the smallest compatible design (03–08); complete the Windows proof of concept before production integration.
4. Implement only the next approved roadmap phase. Do not silently implement the entire catalog.
5. Use effect IDs (E01–E45) and requirement IDs to link changes to tests and acceptance evidence. Keep the catalog, priority and deferred items intact.
6. Run regression, security and performance checks at every phase. Report failed, blocked and untested items honestly.

## Normative vocabulary

- **MUST / MUST NOT:** binding requirement for released scope.
- **SHOULD:** preferred approach; document measured reasons for alternatives.
- **MAY:** optional design choice.
- **PROPOSED:** unverified technical approach, target or UX choice; resolve in audit/POC.
- **POC:** research gate; not a promise of support or implementation.
- **P0–P3:** delivery priority, not security severity. Dependencies and gates take precedence over priority.
- **PASS / FAIL / BLOCKED / NOT TESTED / N/A:** evidence dispositions. Mark N/A with rationale; never infer PASS from compilation.

## Document index

| File | Role |
|---|---|
| [00-PRODUCT-VISION.md](00-PRODUCT-VISION.md) | Product scope and boundaries |
| [01-MANDATORY-RULES.md](01-MANDATORY-RULES.md) | Non-negotiable constraints |
| [02-ARCHITECTURE-AUDIT.md](02-ARCHITECTURE-AUDIT.md) | Read-only audit and baseline |
| [03-SYSTEM-ARCHITECTURE.md](03-SYSTEM-ARCHITECTURE.md) | Proposed interfaces and lifecycle |
| [04-RENDERING-SPECIFICATION.md](04-RENDERING-SPECIFICATION.md) | GPU overlay, compositing and recovery |
| [05-PARTICLE-ENGINE.md](05-PARTICLE-ENGINE.md) | Shared particle model |
| [06-PHYSICS-ENGINE.md](06-PHYSICS-ENGINE.md) | Time, forces and material behavior |
| [07-COLLISION-ENGINE.md](07-COLLISION-ENGINE.md) | Window awareness and occlusion |
| [08-SURFACE-ACCUMULATION.md](08-SURFACE-ACCUMULATION.md) | Per-surface deposition |
| [09-SEASONAL-EFFECTS.md](09-SEASONAL-EFFECTS.md) | E01–E06 |
| [10-WEATHER-EFFECTS.md](10-WEATHER-EFFECTS.md) | E07–E12 |
| [11-AMBIENT-EFFECTS.md](11-AMBIENT-EFFECTS.md) | E13–E20 |
| [12-LIVING-DESKTOP.md](12-LIVING-DESKTOP.md) | E21–E25 |
| [13-FESTIVE-EFFECTS.md](13-FESTIVE-EFFECTS.md) | E26–E32 |
| [14-WINDOW-MOTION.md](14-WINDOW-MOTION.md) | E33–E41 |
| [15-CURSOR-EFFECTS.md](15-CURSOR-EFFECTS.md) | E42–E45 |
| [16-DYNAMIC-EFFECTS.md](16-DYNAMIC-EFFECTS.md) | Contextual rules |
| [17-EFFECT-STUDIO.md](17-EFFECT-STUDIO.md) | Declarative preset editor |
| [18-SETTINGS-AND-UX.md](18-SETTINGS-AND-UX.md) | Settings, accessibility, defaults |
| [19-MISSION-CONTROL-INTEGRATION.md](19-MISSION-CONTROL-INTEGRATION.md) | Existing feature preservation |
| [20-SECURITY-AND-PRIVACY.md](20-SECURITY-AND-PRIVACY.md) | Threat model and safeguards |
| [21-PERFORMANCE-STANDARDS.md](21-PERFORMANCE-STANDARDS.md) | Budgets and benchmark protocol |
| [22-TESTING-STRATEGY.md](22-TESTING-STRATEGY.md) | Test plan |
| [23-ACCEPTANCE-CRITERIA.md](23-ACCEPTANCE-CRITERIA.md) | Release gates and coverage register |
| [24-IMPLEMENTATION-ROADMAP.md](24-IMPLEMENTATION-ROADMAP.md) | Phases and priority |
| [25-AGENTS-INTEGRATION.md](25-AGENTS-INTEGRATION.md) | Agent workflow and AGENTS.md integration |
| [26-EVENT-THEMES.md](26-EVENT-THEMES.md) | Event themes, E46–E57, personal dates, Decorate mode |

## Installation of this documentation

Extract the ZIP at the Velora repository root so that `docs/docs-effects/README.md` exists. Do not overwrite existing documents without reviewing the diff. No executable code, assets, shaders, system changes or actual audit results are included. The ZIP contains exactly 27 Markdown files. The AGENTS.md text in document 25 is a proposed merge snippet, not an additional file.

## Open decisions

Actual Rust version, supported Windows builds, existing renderer and window tracking, cross-process/elevated window support, overlay occlusion strategy, DPI context, virtual-desktop APIs, settings migration, device-loss strategy and benchmark hardware are **unverified**. Record verified API constraints and sources in the audit. If a requirement is incompatible with supported APIs, stop at the relevant gate; offer a bounded fallback rather than silently claiming completion.

