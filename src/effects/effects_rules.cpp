#include "effects/effects_rules.h"

#include "effects/effects_themes.h"
#include "effects/event_calendar.h"

#include <algorithm>
#include <cstdlib>
#include <vector>

namespace mc::effects {

namespace {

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
    case RuleTrigger::UserBirthday: return cfg.birthdayMonth > 0 && cfg.personalEvents.empty() && w.month == cfg.birthdayMonth && w.day == cfg.birthdayDay;
    case RuleTrigger::WeatherRain: return cfg.weather.enabled && ctx.weatherFresh && (ctx.weather == WeatherCondition::Rain || ctx.weather == WeatherCondition::Storm);
    case RuleTrigger::WeatherSnow: return cfg.weather.enabled && ctx.weatherFresh && ctx.weather == WeatherCondition::Snow;
    case RuleTrigger::ExplicitTaskDone: return ctx.explicitTaskCompleted;
    }
    return false;
}

}  // namespace

bool isVietnameseTetWindow(int year, int month, int day) {
    // Lunar 29/12 through 6/1: the window of the old 2024-2036 table, now for every year 1900-2199.
    static constexpr DateRule kTet{DateRuleKind::Lunar, 1, 1, 0, 1, 2, 5};
    return isActiveOn(kTet, {year, month, day});
}

bool isVietnameseMidAutumnWindow(int year, int month, int day) {
    static constexpr DateRule kMidAutumn{DateRuleKind::Lunar, 8, 15, 0, 1, 2, 1};
    return isActiveOn(kMidAutumn, {year, month, day});
}

long long localSeconds(const LocalWallClock& w) {
    return daysFromCivil({w.year, w.month, w.day}) * 86400LL + w.hour * 3600LL + w.minute * 60LL + w.second;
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

    // Candidates: personal and calendar themes, then the user's rules, by priority (themes first on a tie), then id.
    struct Candidate {
        int priority;
        std::string id;
        const ThemeDescriptor* theme = nullptr;
        const DynamicRule* rule = nullptr;
        std::string banner;
        long long target = -1;
    };
    std::vector<Candidate> cands;
    const auto& w = ctx.wall;
    const SolarDate today{w.year, w.month, w.day};
    auto addTheme = [&](const ThemeDescriptor* t, int priority, std::string banner = {}, long long target = -1) {
        if (t) cands.push_back({priority, t->id, t, nullptr, std::move(banner), target});
    };

    for (const auto& e : cfg.personalEvents) {
        if (!personalEventActive(e, w)) continue;
        const ThemeDescriptor* t = themeById(personalEventThemeId(e));
        long long target = -1;
        if (e.kind == PersonalEventKind::Countdown) {
            const long long now = localSeconds(w);
            const int year = e.year != 0 ? e.year : w.year;
            SolarDate d = clampToMonth(year, e.month, e.day);
            target = localSeconds({d.year, d.month, d.day, e.hour, e.minute, 0});
            if (e.year == 0 && target + 3600 < now) {
                d = clampToMonth(year + 1, e.month, e.day);
                target = localSeconds({d.year, d.month, d.day, e.hour, e.minute, 0});
            }
        }
        addTheme(t, 95, e.label, target);
    }
    if (cfg.firstRunDate.size() == 10) {
        const int fy = std::atoi(cfg.firstRunDate.substr(0, 4).c_str());
        const int fm = std::atoi(cfg.firstRunDate.substr(5, 2).c_str());
        const int fd = std::atoi(cfg.firstRunDate.substr(8, 2).c_str());
        const SolarDate d = clampToMonth(w.year, fm, fd);
        if (fy > 0 && w.year > fy && d.month == w.month && d.day == w.day) {
            const int years = w.year - fy;
            addTheme(themeById("me-first-launch"), 94,
                     years == 1 ? std::string() : "Tr\xC3\xB2n " + std::to_string(years) + " n\xC4\x83m c\xC3\xB9ng Velora");
        }
    }
    if (cfg.morningGreeting && ctx.morningGreetingDue) addTheme(themeById("me-morning"), 96);
    if (cfg.bedtimeHour >= 0) {
        const int b = cfg.bedtimeHour;
        const bool night = b >= 5 ? (w.hour >= b || w.hour < 5) : (w.hour >= b && w.hour < 5);
        if (night) addTheme(themeById("weather-midnight"), 60);
    }

    const int dayKey = w.year * 10000 + w.month * 100 + w.day;
    if (dayKey != cachedDayKey_) {
        cachedDayKey_ = dayKey;
        dayThemes_.clear();
        const auto& cat = themeCatalog();
        for (std::size_t i = 0; i < cat.size(); ++i)
            for (const auto& r : cat[i].when)
                if (isActiveOn(r, today)) { dayThemes_.push_back(int(i)); break; }
    }
    for (int i : dayThemes_) {
        const ThemeDescriptor& t = themeCatalog()[std::size_t(i)];
        if (!themeAutoEnabled(cfg, t) || !themeDateActive(t, w)) continue;
        long long target = -1;
        for (const auto& l : t.layers)
            if (l.effectId == EffectId::E55_TextBanner && l.params.style == std::uint8_t(BannerStyle::Countdown))
                for (const auto& r : t.when)
                    if (const auto win = nextWindow(r, today)) target = localSeconds({win->anchor.year, win->anchor.month, win->anchor.day, 0, 0, 0});
        addTheme(&t, t.priority, {}, target);
    }

    for (const auto& r : cfg.rules)
        if (r.enabled) cands.push_back({r.priority, r.id, nullptr, &r, {}, -1});
    std::stable_sort(cands.begin(), cands.end(), [](const Candidate& a, const Candidate& b) {
        if (a.priority != b.priority) return a.priority > b.priority;
        if ((a.theme != nullptr) != (b.theme != nullptr)) return a.theme != nullptr;
        return a.id < b.id;
    });

    for (const Candidate& c : cands) {
        if (c.theme) {
            ev.ruleMatched = true;
            ev.themeId = c.theme->id;
            ev.matchedRuleId = "theme:" + ev.themeId;
            ev.matchedRuleName = c.theme->nameEn;
            ev.bannerText = c.banner.empty() ? std::string(c.theme->greetingVi) : c.banner;
            ev.countdownTargetSec = c.target;
            ev.statusReason = std::string("Theme: ") + c.theme->nameEn;
            return ev;
        }
        const DynamicRule* r = c.rule;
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
