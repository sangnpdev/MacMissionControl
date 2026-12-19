# 26 — Event themes

Status: implemented on `feature/seasonal-events` (Phase 16, see [24](24-IMPLEMENTATION-ROADMAP.md)). Decisions: [ADR-016](../decisions/ADR-016-event-themes-as-data.md) (themes as data) and [ADR-017](../decisions/ADR-017-decorate-mode.md) (Decorate mode).

## What a theme is

A theme is data, not code (`src/effects/effects_themes.cpp`):

- an id, English and Vietnamese names, an emoji and a group;
- the dates it turns on by itself (`DateRule`: fixed solar date, Vietnamese lunar date, nth weekday, Easter, or a table);
- up to 8 effect layers (`kMaxPresetLayers`) built from E01–E57;
- the stickers that Decorate mode offers for it;
- an optional greeting shown in the E55 banner.

There are 71 themes in 6 groups:

| Group | Themes |
|---|---|
| Vietnamese holidays | `vn-tet`, `vn-tet-eve`, `vn-mid-autumn`, `vn-new-year`, `vn-doan-ngo`, `vn-nguyen-tieu`, `vn-vu-lan`, `vn-national-day`, `vn-reunification`, `vn-hung-kings`, `vn-women-2010`, `vn-teachers`, `vn-kitchen-gods` |
| International | `int-christmas`, `int-halloween`, `int-valentine`, `int-white-valentine`, `int-easter`, `int-st-patrick`, `int-thanksgiving`, `int-earth-day`, `int-womens-day`, `int-childrens-day`, `int-pride`, `int-diwali`, `int-tanabata`, `int-hanami`, `int-dia-muertos`, `int-april-fools` |
| Seasons & weather | `season-spring`, `season-summer`, `season-autumn`, `season-winter`, `weather-rain`, `weather-storm`, `weather-fog`, `weather-golden-hour`, `weather-midnight`, `weather-after-rain`, `weather-windy`, `weather-ocean` |
| Sky & fantasy | `sky-aurora`, `sky-meteor`, `sky-eclipse`, `sky-blood-moon`, `sky-solar-system`, `sky-milky-way`, `sky-black-hole`, `sky-stardust`, `sky-enchanted-forest`, `sky-deep-ocean`, `sky-butterfly-dream`, `sky-crystal`, `sky-celestial`, `sky-whale` |
| Personal | `me-birthday`, `me-anniversary`, `me-graduation`, `me-countdown`, `me-surprise`, `me-first-launch`, `me-morning` |
| Tech | `tech-digital-rain`, `tech-cyberpunk`, `tech-vhs`, `tech-pixel-world`, `tech-arcade`, `tech-liquid-glass`, `tech-digital-ocean`, `tech-music`, `tech-quantum`, `tech-terminal` |

## Calendar

`src/effects/event_calendar.cpp` is pure and has unit tests.

- **Lunar dates.** Hồ Ngọc Đức's astronomical algorithm with time zone UTC+7, valid for 1900–2199.
  - Vietnamese dates can differ from Chinese ones. Tết 2030 is 2 February in Vietnam and 3 February in China, because the new moon falls at 23:07 UTC+7.
  - The table that hard-coded Tết before this phase had copied China's dates. It was replaced.
- **Lunar day 30.** It does not exist in a 29-day month. A rule for day 30 falls back to day 29.
- **Other dates.**
  - Easter uses the Meeus/Jones/Butcher algorithm.
  - Thanksgiving is the 4th Thursday of November.
  - Diwali uses a table (Drik Panchang, 2026–2030). Outside the table it does not turn on.
- **Theme windows.** A theme may start before its date and end after it: Tết runs from 2 days before to 5 days after.
  - `firstDayFromHour` limits the first day. New Year turns on at 18:00 on 31 December.
  - `lastDayUntilHour` limits the last day. The New Year's Eve fireworks end at 01:00.
- **Caching.** The rule engine works out the themes once per local day.

## Choosing what shows

`DynamicRuleEngine::evaluate` (pure) decides what shows.

1. Turning effects off and suppression (Mission Control, fullscreen, battery saver, lock) always win.
2. Calendar themes and personal dates are considered only when `automationEnabled` is on. Themes picked by hand (`manualThemeIds`, up to 4) work without it.
4. Themes stack. The calendar's winning theme comes first, then the hand-picked themes in the order they were picked. A layer with the same effect and style as an earlier one is drawn once, and at most 16 layers are drawn (`kMaxEffectiveLayers`). Picking a fifth theme drops the oldest pick. The stickers of every theme on screen are shown.
3. The candidates are sorted by priority, highest first. On a tie, themes come before rules, then ids decide.

| Candidate | Priority |
|---|---|
| Morning greeting (8 s) | 96 |
| A personal date | 95 |
| Velora anniversary (from the second year) | 94 |
| Tết eve | 92 |
| Tết | 90 |
| Other holidays | 40–88 |
| Bedtime (night theme from the chosen hour until 05:00) | 60 |
| User rules | their own priority |

Each theme can be set to turn on by itself or not (`themeAuto`). The defaults:

- On by default: Vietnamese holidays, Christmas, Halloween, Valentine's Day, New Year, International Women's Day, Children's Day.
- Off by default: niche and fantasy themes.

`composeEffectiveLayers` builds the layers in this order:

1. the automatic theme or rule;
2. otherwise the theme picked by hand;
3. otherwise the user's own layers.

The motion and cursor layers are then added, up to 8 layers in all.

## Effect building blocks E46–E57

All of them follow the existing rules:

- fixed 60 Hz step and bounded pools (4096 particles, 48 entities);
- click-through overlay;
- nothing runs while effects are off;
- under Reduce Motion they jump or calm down, and no flash happens unless the user opts in.

| Id | Name | Styles | Notes |
|---|---|---|---|
| E46 | Fireworks | Classic, Gold (willow), Peony | Rockets climb and burst. **At most 3 bursts per second per monitor** (unit-tested). Under Reduce Motion there are no rockets, only slow twinkles. |
| E47 | Sky lanterns | Paper, Star | Rise at a steady pace with depth scaling and a warm flicker. |
| E48 | Water lanterns | Lotus, Candle | Float on a calm water strip at the bottom of the work area and bob. |
| E49 | Themed drift | 16 items (lucky envelope, lotus/tulip/marigold petals, bamboo leaf, clover, gold coin, star, feather, candy, letter, crystal heart, glow spore, white chocolate, graduation cap, pixel coin) | Each item has its own fall, tumble and flutter. Falling items settle on window ledges like petals. Hearts and spores rise. Caps are thrown up from the bottom. |
| E50 | Flyers | Dove, paper plane, bat, ghost, Lạc bird, reindeer sleigh, golden carp, jellyfish, sky whale | Enter from off screen on a gentle path, flap their wings, bank with their climb and veer away from the pointer. The sleigh leaves gold sparkles. |
| E51 | Ledge decor | Vietnam flag, wish strips, diya, candle, marigold garland, Easter egg, sprout, crystal, pumpkin | Stand on window tops, clear of the caption buttons (right 140 DIP) and off maximized windows. They pop in on a spring, swing when the window is shoved and settle like the snow on the ledges. |
| E52 | Walkers | Rabbit, pixel critter, dragon boat | The rabbit hops, the critter steps, the boat rows in strokes on the water strip. Walkers are startled by the pointer. |
| E53 | Sky backdrop | Full moon, blood moon, solar eclipse, Milky Way, solar system, black hole, bronze drum, ancient clouds, golden hour, halo | Drawn behind everything. The black hole also pulls particles in. |
| E54 | Screen atmosphere | Tint mist, scanlines, neon edges, pride ribbon, data waves, ocean shimmer, glitch | Opacity is capped at 15 %. Glitch is opt-in (`flashOptIn`), at most one short slice every 4 s, never under Reduce Motion, and never covers the whole screen. |
| E55 | Text banner | Countdown, Greeting | A frosted pill at the top centre that slides down and fades in, like a macOS notification. A greeting shows for 10 s. A countdown stays during its last hour; before that it shows for 12 s every 10 minutes. Text layouts are cached until the text changes. |
| E56 | Quantum links | — | Up to 64 drifting points per monitor, with up to 128 fading links between near ones. |
| E57 | Music pulse | — | Glow and motes follow the system output level. See *Privacy*. |

E07 gained a *Liquid Glass* style: beads on window glass and no streaks. E20 gained a *Terminal* style: amber or green rows.

## Personal dates

`EffectsConfig::personalEvents` holds up to 32 entries. Each entry has:

- a kind: birthday, anniversary, graduation, countdown or surprise;
- a day and month;
- a year, or 0 for every year;
- an hour, for a countdown;
- a label of at most 64 bytes;
- an optional theme.

How they behave:

- 29 February is clamped to 28 February in other years.
- A countdown is active from 24 h before its moment until 1 h after, and shows the time left in the banner.
- The dates are edited on the *Themes* tab of Control Center.

`schemaVersion` 2 adds `manualThemeIds`, `themeAuto`, `personalEvents`, `firstRunDate`, `bedtimeHour` and `morningGreeting`. Loading a version 1 file works like this:

- The file is first copied once to `effects.v1.json.bak`.
- A single `manualThemeId` string, written before themes could stack, is still read and becomes a one-item `manualThemeIds`.
- An old `birthdayMonth`/`birthdayDay` becomes a personal birthday.

## Decorate mode

Users place a theme's stickers on the screen, for example a snowman, gift boxes or Santa for Christmas, or a picture of their own (PNG/JPG). Each sticker can be dragged anywhere, turned through 360° and sized. Details are in [ADR-017](../decisions/ADR-017-decorate-mode.md).

- Stickers are saved per theme in `%LOCALAPPDATA%\MissionControl\decor.json`. The save is atomic and keeps a `.bak`.
- Positions are stored as fractions of the monitor, so they survive a resolution change.
- The overlay draws a theme's stickers, click-through, whenever that theme is on screen. They pop in one after another on a spring.

## Privacy and security

- E57 opens the default output endpoint's `IAudioMeterInformation` only while E57 runs. It reads one peak number per frame and nothing else:
  - no audio data;
  - no capture;
  - no per-application information.
  - It is closed as soon as E57 stops.
- Custom pictures go through the existing importer (`EffectAssets::importCustomTexture`):
  - at most 2 MiB and 512×512 pixels;
  - re-encoded to a managed PNG named by a content hash, so user paths are never stored.
- Theme ids, personal event ids and texture ids are checked with `isSafeManagedAssetId`. A bad item in `decor.json` is dropped; a bad file is ignored as a whole.
- No network access, no registry writes and no executable content were added.

## Acceptance

| Id | Criterion | Evidence |
|---|---|---|
| TH-AC-01 | Lunar dates match the Vietnamese calendar for Tết and Mid-Autumn 2026–2040 | `event_calendar_vietnamese_lunar_and_rules` (unit) |
| TH-AC-02 | Every theme resolves, has ≤ 8 layers and valid styles | `effects_themes_catalog_and_resolution` (unit) |
| TH-AC-03 | Priority and composition (automatic theme > hand-picked > layers) | `effects_compose_theme_layers` (unit) |
| TH-AC-04 | Every effect and every style is bounded and finite after a 10 s clock jump and 10 s of running | `effects_event_theme_building_blocks_bounded_every_style` (unit) |
| TH-AC-05 | Fireworks ≤ 3 bursts/s per monitor; no rockets under Reduce Motion | same test |
| TH-AC-06 | Banner shows and hides by itself; countdown under an hour stays | same test |
| TH-AC-07 | Ledge decor stands on the window top, clear of caption buttons, and springs in | same test |
| TH-AC-08 | `decor.json` round-trips; fields are clamped; bad items and files are rejected; the hit test follows the turn | `effects_decor_model_roundtrip_clamps_and_hit` (unit) |
| TH-AC-09 | Schema v1 → v2 migration and validation | `effects_config_and_preset_validation_security` (unit) |
| TH-AC-10 | RAM under 200 MB with themes running | `benchmarks/effects-bench.ps1`, see [results](../benchmarks/event-themes.md) |
