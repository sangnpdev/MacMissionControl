#pragma once
// Event themes as data (26-EVENT-THEMES.md, ADR-016): a theme is a short list of effect layers plus the dates it
// turns on by itself. Pure: no <windows.h>; tested in tests/unit_tests.cpp.
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "effects/effects_rules.h"
#include "effects/effects_simulation.h"
#include "effects/effects_types.h"
#include "effects/event_calendar.h"

namespace mc::effects {

enum class ThemeGroup : std::uint8_t { VietnamHoliday, International, SeasonWeather, Celestial, Personal, Tech, Count };

struct ThemeDescriptor {
    const char* id = "";
    const char* nameEn = "";
    const char* nameVi = "";
    const char* emoji = "";
    ThemeGroup group = ThemeGroup::SeasonWeather;
    std::vector<DateRule> when;      // empty = only by hand (or by a personal event)
    int firstDayFromHour = 0;        // the window's first day starts at this hour (New Year's Eve: 18)
    int lastDayUntilHour = 24;       // and its last day ends at this hour (the Tet eve fireworks: 1)
    bool autoByDefault = false;
    int priority = 50;               // higher wins; ties by id
    std::vector<EffectLayerConfig> layers;  // <= kMaxPresetLayers
    std::vector<SpriteKind> stickers;       // what Decorate mode offers for this theme
    const char* greetingVi = "";     // E55 text when the theme has a greeting banner
};

const std::vector<ThemeDescriptor>& themeCatalog();
const ThemeDescriptor* themeById(std::string_view id);
const char* themeGroupNameVi(ThemeGroup g);
const char* themeGroupNameEn(ThemeGroup g);

// Whether the calendar may turn this theme on (the user's per-theme switch, else the theme's default).
bool themeAutoEnabled(const EffectsConfig& cfg, const ThemeDescriptor& t);
// The calendar window holds this moment (hour limits included).
bool themeDateActive(const ThemeDescriptor& t, const LocalWallClock& w);
// The next day the theme starts by itself, from `today` (today if it is on now); nullopt for hand-only themes.
std::optional<SolarDate> themeNextDate(const ThemeDescriptor& t, SolarDate today);

// The theme a personal event shows: the event's own choice, else the kind's theme.
const char* personalEventThemeId(const PersonalEvent& e);
// The event is on at this moment. Countdown: from 24 h before its moment until 1 h after.
bool personalEventActive(const PersonalEvent& e, const LocalWallClock& w);

// Themes on screen now: the calendar's theme first, then the hand-picked ones in the order they were picked. No repeats.
std::vector<const ThemeDescriptor*> activeThemes(const EffectsConfig& cfg, const RuleEvaluation& eval);

// Layers the overlay draws: the layers of every active theme (a layer with the same effect and style as an earlier one
// is dropped), else the rule's effect, else the user's layers; then the motion and cursor layers. Never more than
// kMaxEffectiveLayers.
std::vector<EffectLayerConfig> composeEffectiveLayers(const EffectsConfig& cfg, const RuleEvaluation& eval);

}  // namespace mc::effects
