# 16 — Dynamic Effects

A local declarative Rule Engine implements Trigger -> Condition -> Action. It changes effective effect selection, not Windows settings or unrelated application behavior. No scripts, commands, plugins or arbitrary network actions.

## DYN-01: Trigger and rule model

A versioned rule has ID, enabled flag, priority, trigger kind, whitelisted predicates, action, cooldown, optional time window, and explicit scope. Supported candidates: local time/calendar, explicit user event, focus/fullscreen/session/power changes, overview lifecycle, optional weather. Task completion requires a verified existing explicit event or user action; never infer completion from keystrokes, application contents or surveillance. Evaluate state changes and next scheduled deadline, not each render frame. Rule count and predicate complexity bounded. Reject cycles and arbitrary expressions.

| Trigger/condition | Proposed action |
|---|---|
| Morning | Summer Breeze E05 |
| Evening | Fireflies E13 |
| Midnight | Stardust E14 |
| Rain from opt-in weather source | Rain E07 |
| December | Winter Snow E01 |
| Christmas | E28 |
| Vietnamese Lunar New Year | E26 |
| Mid-Autumn | E27 |
| Birthday (user-defined date) | E32 |
| Explicit task completion | finite confetti E29 |
| Focus mode | reduce or suspend |
| Game or fullscreen video | pause according to policy |
| Low battery | lower quality/suspend |
| Lock or sleep/hibernate | hide, halt render |
| Resume | validate session/scene, restore eligible intent |
| Overview opens | suppression before first frame |
| Overview closes | restore after final frame |

## DYN-02: Resolution

Hard safety (session lock, inaccessible desktop, render fault, unsupported context) and master disable always win. Then overview suppression, app/monitor exclusions, accessibility and explicit power/fullscreen restrictions. Manual preset selection overrides normal rules until user-defined expiry or re-enable automation. Rules sorted by priority, then stable ID; tie behavior documented. One active atmosphere composition by default, bounded layer overrides and explicit separate Motion/Cursor slots. Multiple suspension reasons use tokens/set, not a single boolean; releasing one reason cannot resume while another remains. Reevaluate on resume, but do not replay missed bursts.

Schedules use wall clock with timezone/DST handling while cooldown uses monotonic active time. Lunar festivals are locale/year-dependent; require verified local calendar data or editable dates, never assume fixed Gregorian date. Store user dates locally, no personal name needed. Provide preview of next activation and conflict reason.

## DYN-03: Optional weather

Off by default. Require consent and disclose provider, approximate user-selected city/region, request frequency, caching and retention. Do not require precise GPS, app data or background surveillance. Use HTTPS, bounded timeouts/retries, cached result with expiry, clear stale indication, no blocking UI. Network unavailable => base manual/scheduled effects remain functional; do not fabricate weather. Disable stops network requests and removes cached location on request. Provider/API choice and terms to be reviewed separately before implementation.

## DYN-04: Tests

Fake clocks for timezone changes, DST, calendar date changes, missed deadlines and system resume; deterministic ordering and cooldown; multiple simultaneous suppression tokens; master off cannot be overridden; manual override honored; invalid rule rejected with actionable message; weather off means zero network; timeout/stale weather falls back; no task-completion surveillance. Verify every trigger against actual supported event source during audit/POC. Show intended/effective preset and reason when paused.

