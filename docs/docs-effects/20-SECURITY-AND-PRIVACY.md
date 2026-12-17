# 20 — Security and privacy

**Status:** threat model and requirements only, not a vulnerability assessment. Verify official API contracts and actual dependency/FFI behavior in audit. No claims of security review completion.

## SEC-01: Assets, trust boundaries and adversaries

Assets: user input/focus, private application contents, local settings, process stability, graphics resources, user location (optional weather), preset and texture data, and existing overview functionality. Trust boundaries: untrusted preset/asset files; Windows event payloads and changing handles; untrusted API responses; Rust/FFI/COM boundary; optional worker IPC; shared settings; external asset/dependency supply chain. Potential adversaries: malformed or hostile preset author, local unprivileged process sending unexpected events, compromised dependency or weather provider, and accidental overload.

| Threat | Required control | Test/evidence |
|---|---|---|
| Overlay blocks input or mimics trusted prompts | click-through/non-activating; no trusted UI impersonation/protected surfaces | cross-process input & secure-desktop test |
| Data collection via input/window APIs | geometry-only; transient pointer/button signal; no contents/keylogging/logging | code review and runtime inspection |
| HWND reuse/stale scene | generation and visibility validation; hide unknown | destroyed/reused fixture |
| Preset code execution | strict declarative schema; no scripts/shaders/URLs/commands | malicious field tests |
| Parser/asset exhaustion | encoded/decoded/count/depth limits; checked arithmetic | fuzz/decompression limit tests |
| Path traversal/symlink | managed asset IDs; canonical boundary and safe opening | traversal/link tests |
| Resource denial | global caps, bounded queues, cancellation | stress/fault tests |
| Unsafe FFI misuse | explicit ownership, pointer validity, thread and lifetime invariants | review + targeted tests |
| Weather privacy | opt-in, coarse selected region, HTTPS, TTL/no secrets in log | network off/consent tests |
| Worker IPC abuse | current-user scoped endpoint, bounded typed messages, fail closed | invalid messages / peer failure tests |
| Dependency/asset supply chain | pinned/audited deps, license/provenance, no remote executable updates | lockfile diff, license & advisory review |
| Settings corruption | validated atomic writes, backup/migration | interruption and rollback tests |

## SEC-02: Least privilege and privacy

Normal-user native APIs only. Do not elevate, bypass UAC, access secure desktop, patch DWM/Explorer, inject into arbitrary processes or install drivers. Do not request screen recording/capture, OCR, app content or process memory for effects. No raw window title, file path or application content needed. App identity for filters only as necessary, no persistence of activity. Raw pointer trail uses a tiny bounded volatile buffer only for visual effect; never log, transmit or persist. Click ripple receives transient minimal event only, no keystroke recording. No effect telemetry by default. Logs contain aggregate diagnostics and sanitized error codes; never tokens, environment secrets, precise location, raw input or arbitrary title/content.

## SEC-03: Data lifecycle

Store settings and approved local assets via existing platform user-data boundary, no admin/global writes. Clear particle/deposit/entity and input state on disable; clear transient input at lock and session changes. Exclusions/rules/presets remain local, reset/delete supported. Weather cached only under explicit opt-in with documented TTL and delete control. Do not expose local file content via imports or unsafe logs. Do not include absolute paths or secrets in exported presets.

## SEC-04: Secure coding

Avoid unsafe when wrappers suffice; isolate unsafe blocks with written invariants (valid length, alignment, lifetime, ownership, thread affinity, error handling). Check Win32 HRESULT/error results, handle invalidation, numeric overflow and nonfinite physics. Use bounded allocations/queues, no panic across FFI, no blocking callbacks. Handle poisoned state/failure without global crash where possible; no claim same-process fatal faults can always be contained. Review dependencies and lockfile; run repository-approved advisory/license checks, report tool/date and unresolved issues, no invented results. Fuzz parsers and geometry at minimum. Reject malicious config before allocations. Use safe temp/atomic replace in appropriate directory.

## SEC-05: Release review

Document finding ID, severity, file/symbol, evidence, affected versions, risk, mitigation, owner, regression test and status. Classify security severity separately from delivery P0/P1 priority. Block unresolved critical/high issues affecting new scope unless maintainer explicitly changes release scope; do not suppress failures or bypass tests. Report limits such as unsupported protected window geometry honestly. No actual security findings are asserted by this spec.

