#pragma once
// Pure Dynamic Effects declarative Rule Engine (16-DYNAMIC-EFFECTS.md, DYN-01..DYN-04).
// Deterministic, fake-clock testable, zero <windows.h>, zero scripts or network I/O.
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include "effects/effects_types.h"

namespace mc::effects {

struct LocalWallClock {
    int year = 2026;
    int month = 1;  // 1..12
    int day = 1;    // 1..31
    int hour = 12;  // 0..23
    int minute = 0; // 0..59
    int second = 0; // 0..59
};

enum class WeatherCondition : std::uint8_t { Unknown, Clear, Cloudy, Rain, Snow, Storm };

struct RuleContext {
    LocalWallClock wall;
    double monotonicSec = 0.0;
    std::uint32_t suppressionMask = SuppressNone;
    bool reduceMotion = false;
    WeatherCondition weather = WeatherCondition::Unknown;
    bool weatherFresh = false;
    bool explicitTaskCompleted = false;  // Edge-triggered explicit user event (never inferred from typing)
    bool morningGreetingDue = false;     // the first unlock after 05:00 today, for a few seconds (cfg.morningGreeting)
};

struct RuleEvaluation {
    bool suppressed = false;
    std::uint32_t suppressionMask = SuppressNone;
    bool ruleMatched = false;
    std::string matchedRuleId;
    std::string matchedRuleName;
    std::optional<EffectId> automatedEffect;
    bool burstTriggered = false;
    std::string statusReason;
    std::string themeId;              // the theme the calendar or a personal event turned on; empty = none
    std::string bannerText;           // E55 Greeting text (UTF-8); empty = the theme's own greeting
    long long countdownTargetSec = -1;  // E55 Countdown target, local seconds since 1970-01-01; -1 = none
};

// Local wall time as seconds since 1970-01-01 (no time zone: both sides are local).
long long localSeconds(const LocalWallClock& w);

// Accurate local calendar helpers (including precomputed Vietnamese Lunar New Year & Mid-Autumn 2024-2036).
bool isVietnameseTetWindow(int year, int month, int day);
bool isVietnameseMidAutumnWindow(int year, int month, int day);

class DynamicRuleEngine {
public:
    RuleEvaluation evaluate(const EffectsConfig& cfg, const RuleContext& ctx);
    void resetCooldowns() { lastFiredMonotonic_.clear(); }

private:
    std::map<std::string, double> lastFiredMonotonic_;
    // Lunar dates cost trigonometry: the list of themes whose day window holds today is kept for the day.
    int cachedDayKey_ = -1;
    std::vector<int> dayThemes_;  // indexes into themeCatalog(), sorted by priority then id
};

std::string formatSuppressionReason(std::uint32_t mask);

}  // namespace mc::effects
