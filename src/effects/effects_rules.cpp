#include "effects/effects_rules.h"

#include <algorithm>
#include <vector>

namespace mc::effects {

namespace {

struct DateRange {
    int year, m1, d1, m2, d2;
};

int dayKey(int m, int d) { return m * 100 + d; }

bool inRange(int year, int month, int day, const DateRange* table, std::size_t n) {
    const int k = dayKey(month, day);
    for (std::size_t i = 0; i < n; ++i) {
        if (table[i].year == year && k >= dayKey(table[i].m1, table[i].d1) && k <= dayKey(table[i].m2, table[i].d2))
            return true;
    }
    return false;
}

// Verified Gregorian dates for Vietnamese Tet Nguyen Dan (29th/30th Lunar Dec through 5th Lunar Jan) 2024-2036.
constexpr DateRange kTetDates[] = {
    {2024, 2, 8, 2, 15},  {2025, 1, 27, 2, 3},  {2026, 2, 15, 2, 22}, {2027, 2, 4, 2, 11},
    {2028, 1, 24, 1, 31}, {2029, 2, 11, 2, 18}, {2030, 2, 1, 2, 8},   {2031, 1, 21, 1, 28},
    {2032, 2, 9, 2, 16},  {2033, 1, 29, 2, 5},  {2034, 2, 17, 2, 24}, {2035, 2, 6, 2, 13},
    {2036, 1, 26, 2, 2},
};

// Verified Gregorian dates for Vietnamese Mid-Autumn Festival (13th-15th of 8th lunar month) 2024-2036.
constexpr DateRange kMidAutumnDates[] = {
    {2024, 9, 15, 9, 18},  {2025, 10, 4, 10, 7}, {2026, 9, 23, 9, 26}, {2027, 9, 13, 9, 16},
    {2028, 10, 1, 10, 4},  {2029, 9, 20, 9, 23}, {2030, 9, 10, 9, 13}, {2031, 9, 29, 10, 2},
    {2032, 9, 17, 9, 20},  {2033, 9, 6, 9, 9},   {2034, 9, 25, 9, 28}, {2035, 9, 14, 9, 17},
    {2036, 10, 2, 10, 5},
};

bool triggerMatches(const DynamicRule& r, const EffectsConfig& cfg, const RuleContext& ctx) {
    const auto& w = ctx.wall;
    switch (r.trigger) {
    case RuleTrigger::TimeMorning: return w.hour >= 6 && w.hour < 12;
    case RuleTrigger::TimeEvening: return w.hour >= 18 && w.hour < 23;
    case RuleTrigger::TimeMidnight: return w.hour >= 23 || w.hour < 5;
    case RuleTrigger::SeasonDecember: return w.month == 12;
    case RuleTrigger::FestivalChristmas: return w.month == 12 && w.day >= 24 && w.day <= 26;
    case RuleTrigger::FestivalTet: return isVietnameseTetWindow(w.year, w.month, w.day);
    case RuleTrigger::FestivalMidAutumn: return isVietnameseMidAutumnWindow(w.year, w.month, w.day);
    case RuleTrigger::FestivalHalloween: return w.month == 10 && w.day >= 29 && w.day <= 31;
    case RuleTrigger::FestivalValentine: return w.month == 2 && w.day == 14;
    case RuleTrigger::FestivalNewYear: return w.month == 1 && w.day == 1;
    case RuleTrigger::UserBirthday: return cfg.birthdayMonth > 0 && w.month == cfg.birthdayMonth && w.day == cfg.birthdayDay;
    case RuleTrigger::WeatherRain: return cfg.weather.enabled && ctx.weatherFresh && (ctx.weather == WeatherCondition::Rain || ctx.weather == WeatherCondition::Storm);
    case RuleTrigger::WeatherSnow: return cfg.weather.enabled && ctx.weatherFresh && ctx.weather == WeatherCondition::Snow;
    case RuleTrigger::ExplicitTaskDone: return ctx.explicitTaskCompleted;
    }
    return false;
}

}  // namespace

bool isVietnameseTetWindow(int year, int month, int day) {
    return inRange(year, month, day, kTetDates, sizeof(kTetDates) / sizeof(kTetDates[0]));
}

bool isVietnameseMidAutumnWindow(int year, int month, int day) {
    return inRange(year, month, day, kMidAutumnDates, sizeof(kMidAutumnDates) / sizeof(kMidAutumnDates[0]));
}

std::string formatSuppressionReason(std::uint32_t mask) {
    if (mask == SuppressNone) return "Active";
    std::string out;
    auto add = [&](const char* s) {
        if (!out.empty()) out += ", ";
        out += s;
    };
    if (mask & SuppressMasterOff) add("Master Off");
    if (mask & SuppressDeviceFault) add("GPU Fault");
    if (mask & SuppressSessionLocked) add("Session Locked");
    if (mask & SuppressOverviewOpen) add("Mission Control Open");
    if (mask & SuppressDesktopUnknown) add("Desktop Transition");
    if (mask & SuppressFullscreen) add("Fullscreen App");
    if (mask & SuppressBatterySaver) add("Battery Saver");
    if (mask & SuppressQuietMode) add("Quiet Mode");
    if (mask & SuppressNoMonitors) add("No Eligible Monitor");
    return out;
}

RuleEvaluation DynamicRuleEngine::evaluate(const EffectsConfig& cfg, const RuleContext& ctx) {
    RuleEvaluation ev;
    ev.suppressionMask = ctx.suppressionMask;
    if (!cfg.masterEnabled) ev.suppressionMask |= SuppressMasterOff;
    if (cfg.quietMode) ev.suppressionMask |= SuppressQuietMode;

    // Hard safety & master disable ALWAYS win over automation (DYN-02, M-20).
    if (ev.suppressionMask != SuppressNone) {
        ev.suppressed = true;
        ev.statusReason = "Paused: " + formatSuppressionReason(ev.suppressionMask);
        return ev;
    }

    if (!cfg.automationEnabled) {
        ev.statusReason = "Manual preset active";
        return ev;
    }
    if (cfg.manualOverride) {
        ev.statusReason = "Manual override active";
        return ev;
    }

    // Sort enabled rules by priority descending, tie-break by stable rule ID ascending (DYN-02).
    std::vector<const DynamicRule*> candidates;
    candidates.reserve(cfg.rules.size());
    for (const auto& r : cfg.rules)
        if (r.enabled) candidates.push_back(&r);
    std::sort(candidates.begin(), candidates.end(), [](const DynamicRule* a, const DynamicRule* b) {
        return a->priority != b->priority ? a->priority > b->priority : a->id < b->id;
    });

    for (const DynamicRule* r : candidates) {
        if (!triggerMatches(*r, cfg, ctx)) continue;
        // Cooldown uses monotonic active time only (never wall clock jumps).
        if (r->trigger == RuleTrigger::ExplicitTaskDone) {
            auto it = lastFiredMonotonic_.find(r->id);
            if (it != lastFiredMonotonic_.end() && (ctx.monotonicSec - it->second) < double(r->cooldownSeconds))
                continue;
            lastFiredMonotonic_[r->id] = ctx.monotonicSec;
            ev.burstTriggered = true;
        }
        ev.ruleMatched = true;
        ev.matchedRuleId = r->id;
        ev.matchedRuleName = r->name;
        ev.automatedEffect = r->actionEffect;
        ev.statusReason = "Rule: " + (r->name.empty() ? r->id : r->name);
        return ev;
    }

    ev.statusReason = "Automation idle (using base preset)";
    return ev;
}

}  // namespace mc::effects
