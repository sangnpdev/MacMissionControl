# ADR-016: Event Themes as Data

- Status: Accepted
- Date: 2026-12-19
- Extends: Velora Effects (docs/docs-effects), Dynamic Effects (16)

## Context

Users asked for about 70 holidays and moods: Vietnamese holidays, international holidays, seasons and weather, sky and fantasy, personal dates, and tech looks. Writing each one as code would mean 70 sets of special cases in the simulation and the renderer.

## Decision

- **A theme is a record** (`ThemeDescriptor` in `src/effects/effects_themes.cpp`): date rules, up to 8 effect layers, stickers and a greeting. Adding a theme adds data, not code.
- **New looks come from 12 reusable building blocks, E46–E57.** These are fireworks, lanterns, themed drift, flyers, ledge decor, walkers, sky backdrops, atmospheres, a text banner, quantum links and a music pulse. Each block has styles. They are simulated in `effects_simulation_themes.cpp` and drawn in `effects_renderer_themes.cpp`, under the same fixed-step, bounded-pool and Reduce Motion rules as E01–E45.
- **The calendar is computed, not tabled.**
  - Vietnamese lunar dates use Hồ Ngọc Đức's algorithm with UTC+7.
  - Easter uses Meeus/Jones/Butcher.
  - Diwali is the only table; it covers 2026–2030 from Drik Panchang.
  - The old hard-coded Tết table, copied from Chinese dates, was removed. Tết 2030 is 2 February in Vietnam.
- **The rule engine stays pure and decides.**
  - Turning effects off and suppression always win.
  - Calendar themes and personal dates need `automationEnabled`. A theme picked by hand does not.
  - The highest priority wins. Themes come before user rules on a tie.
  - The per-day theme list is cached.
- **Config schema 2** adds `manualThemeId`, `themeAuto`, `personalEvents`, `firstRunDate`, `bedtimeHour` and `morningGreeting`. Version 1 files still load: they are backed up once and migrated.
- **E57 reads only the output peak level.** It uses `IAudioMeterInformation` on the default render endpoint, opens it only while E57 runs and closes it when E57 stops. No audio data is read. This keeps M-06: no content capture.

## Consequences

- One unit test runs every effect and every style for 10 s after a 10 s clock jump. It checks pool bounds and finite state, so a new style cannot loop or leak unnoticed.
- The theme list and its defaults are a product decision kept in one file.
- Diwali needs its table extended after 2030.
- New sprites (kinds 35–93) are painted in code (`effects_sprite_art_a.cpp`, `effects_sprite_art_b.cpp`) into the existing atlas. There are no image files and no third-party art.
