# 25 — AGENTS.md integration and Antigravity workflow

## Purpose

These documents are a proposed source of truth for Velora Effects. This ZIP does not add a 28th file. Merge the following section into actual repository AGENTS.md only after reading existing instructions and maintainer approval. Preserve existing policies, hierarchy, language and style; never blindly overwrite or create competing AGENTS files.

## Suggested AGENTS.md section

```markdown
## Velora Effects development

Before any Effects change, read docs/docs-effects/README.md,
00-PRODUCT-VISION.md, 01-MANDATORY-RULES.md, 02-ARCHITECTURE-AUDIT.md,
19-MISSION-CONTROL-INTEGRATION.md, 20-SECURITY-AND-PRIVACY.md,
21-PERFORMANCE-STANDARDS.md, 22-TESTING-STRATEGY.md,
23-ACCEPTANCE-CRITERIA.md and 24-IMPLEMENTATION-ROADMAP.md in that
directory, plus all relevant technical and effect specifications.

Preserve the current Mission Control functionality, visual design and measured
performance. Audit actual source before implementation; record evidence and
do not invent paths, APIs, findings, test results or benchmarks. Follow
M-01–M-20. Use the approved current roadmap phase only; do not implement
other effects or perform unrelated refactors. E02 Golden Mai is P0 and is
distinct from E03 Peach Blossom and E04 Sakura. E38–E41 are POC-only
until separate approval. Do not use DLL injection, DWM/Explorer patches,
privilege bypass, content capture, input recording, Electron/WebView for
effects, unsafe preset scripts, or undisclosed network traffic.

Reuse verified services; keep effects opt-in, isolated, bounded and
click-through. Run functional, regression, security and performance tests
for every phase. Record actual PASS/FAIL/BLOCKED/NOT TESTED and evidence.
Never claim completion with mandatory gates failing or untested. If a
supported API is unavailable, report limitations and seek a scoped decision.
```

## First Antigravity task — copy-ready prompt

> You are working on Velora, the existing native Windows application previously named MacMissionControl. Read all 27 Markdown files under docs/docs-effects in full, plus actual repository AGENTS.md and existing relevant project documentation. Treat M-01–M-20 as mandatory and distinguish proposed architecture, unverified assumptions, planned effects and POC-only ideas. Do not start implementation. Perform Phase 01 read-only architecture audit using 02-ARCHITECTURE-AUDIT.md. Inspect actual source, manifests, renderer, window tracker, lifecycle, settings, overview transition timing, dependencies, tests and Windows API constraints. Record exact file/symbol/commit evidence and distinguish observations from hypotheses. Establish baseline using 21 if supported Windows runtime available; otherwise mark BLOCKED with details. Produce architecture map, reuse matrix, API feasibility matrix, risks, measured baseline, POC plan, minimal integration plan, test and rollback strategy. Do not modify source, run destructive Git commands, add dependencies, change UI or assume all suggested APIs/modules exist. Preserve current work. Stop and present report for review before Phase 02.

## Subsequent phase prompt template

> Implement only approved Phase [XX] from 24, using audit report [reference] and approved design [reference]. Read relevant docs and requirement IDs. First show planned files/symbols and scope, reuse existing services, and state unresolved constraints. Keep existing overview/UX intact, use feature flag and bounded native engine. Do not implement deferred features or POC-only E38–E41 unless separately approved. Test new behavior and regressions, review security, benchmark against actual baseline. Provide changed files, commands, outputs, acceptance IDs, actual statuses, known limitations and rollback steps. Stop at phase gate. Do not claim PASS without executed evidence.

## Report contract

Every agent report contains:
1. Scope, phase, commit, actual source inspected.
2. Requirement/effect coverage; proposed vs verified decisions.
3. Changes and rationale (none for read-only audit).
4. Actual build/test commands and outcomes; not-run cases explicit.
5. Performance deltas and hardware or BLOCKED reason.
6. Security issues, residual risk and compatibility limits.
7. Rollback strategy; next step and approval request.

If source conflicts with docs, report the conflict and request a decision, do not silently reinterpret. A future spec update must preserve traceability IDs, version and reason. Keep user changes and existing documentation intact.

